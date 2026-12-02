#include "stdafx.h"
#include "mcp_load_timeline.h"
#include "mcp_server.h"
#include "mcp_perf.h"
#include "IGame_Level.h"
#include <atomic>
#include <mutex>

extern bool IsMainMenuActive();

namespace mcp_load_timeline
{
bool enabled = false;
bool active = false;
bool frames_on = false;
s64 lua_main_ticks = 0;
lua_sampler lua = {};

namespace
{
	const int max_sections = 256, max_depth = 24, max_async = 48, lua_top = 25;
	const int top_level = -1, dropped_parent = -2;
	const double request_timeout_ms = 60000.0, max_timeline_ms = 15 * 60000.0;

	struct section
	{
		LPCSTR name;
		int parent; // index, top_level or dropped_parent
		s64 ticks, lua;
		u32 count;
	};
	struct async_item
	{
		LPCSTR name, parent;
		s64 ticks;
		u32 count;
	};

	// on_idle phases (mcp_perf marks) in the order a frame passes them; render is marked again after present
	const int phase_seq[] = { mcp_perf::ph_before_frame, mcp_perf::ph_frame_move, mcp_perf::ph_pre_render, mcp_perf::ph_limiter, mcp_perf::ph_render,
		mcp_perf::ph_present, mcp_perf::ph_render, mcp_perf::ph_wait_tasks, mcp_perf::ph_inactive_sleep };
	const int n_seq = sizeof(phase_seq) / sizeof(phase_seq[0]);
	const char* phase_names[mcp_perf::ph_count] = { "before_frame", "frame_move", "pre_render", "limiter", "render", "present", "wait_tasks", "inactive_sleep" };

	s64 qpf = 1;
	DWORD main_tid = 0;
	void (*emitter)(LPCSTR) = nullptr;
	xr_string pending_report; // made before xrGame set the emitter

	// Timeline (main thread)
	u32 gen = 0, gen_counter = 0; // gen 0 = none
	LPCSTR kind = nullptr, pending_kind = nullptr;
	bool startup = false, load_started = false, in_frames = false, key_waiting = false, finish_after_frame = false;
	bool auto_open = false;
	LPCSTR frame_rest = nullptr; // the timeline was requested / the load began in this frame: what ran after its last section
	s64 t_start = 0, last_top_end = 0; // last_top_end: when the section stack last became empty
	u32 rendered_at_begin = 0;
	string256 previous;
	section sections[max_sections];
	int n_sections = 0, dropped = 0;
	int stack[max_depth];
	s64 stack_t0[max_depth], stack_lua0[max_depth];
	int depth = 0, depth_overflow = 0;
	int seq_pos = 0, phase_slot = -1; // stack index of the expected (open) phase of the current frame, -1 none

	// Lua profile (xrGame sampler), started and reported only at safe points
	bool lua_running = false, lua_restart = false, lua_pending = false;
	xr_string pending_json; // a finished timeline waiting for its lua_profile

	// Async work (any thread)
	std::mutex async_lock;
	async_item asyncs[max_async];
	int n_async = 0;
	thread_local LPCSTR tl_async = nullptr; // innermost async scope of this thread

	// A request made off the main thread (level changer on the scheduler thread), taken by the next main-thread request
	std::atomic<s64> worker_request{ 0 };
	std::atomic<LPCSTR> worker_kind{ nullptr };

	inline s64 now()
	{
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		return t.QuadPart;
	}
	inline double ms(s64 ticks) { return double(ticks) * 1000.0 / double(qpf); }
	inline bool on_main() { return GetCurrentThreadId() == main_tid; }

	int find_or_add(LPCSTR name, int parent)
	{
		if (parent == dropped_parent)
			return dropped_parent;
		for (int i = 0; i < n_sections; i++)
			if (sections[i].parent == parent && !xr_strcmp(sections[i].name, name))
				return i;
		if (n_sections == max_sections)
		{
			dropped++;
			return dropped_parent;
		}
		sections[n_sections] = { name, parent, 0, 0, 0 };
		return n_sections++;
	}

	inline int current() { return depth ? stack[depth - 1] : top_level; }

	bool push(LPCSTR name, s64 t)
	{
		if (depth == max_depth)
		{
			depth_overflow++;
			return false;
		}
		stack[depth] = find_or_add(name, current());
		stack_t0[depth] = t;
		stack_lua0[depth++] = lua_main_ticks;
		return true;
	}

	void pop(s64 t)
	{
		if (depth_overflow)
		{
			depth_overflow--;
			return;
		}
		if (!depth)
			return;
		int i = stack[--depth];
		if (i >= 0)
		{
			sections[i].ticks += t - stack_t0[depth];
			sections[i].lua += lua_main_ticks - stack_lua0[depth];
			sections[i].count++;
		}
		if (!depth)
			last_top_end = t;
	}

	void open_phase(int pos)
	{
		seq_pos = pos;
		phase_slot = -1;
		if (pos < n_seq && !depth_overflow && push(phase_names[phase_seq[pos]], now()))
			phase_slot = depth - 1;
	}

	void close_phase(s64 t)
	{
		if (phase_slot >= 0 && depth == phase_slot + 1)
			pop(t);
		phase_slot = -1;
	}

	// mcp_perf mark: the expected phase of the frame ends; if the frame skipped it, the time goes to p
	void on_phase(mcp_perf::phase p)
	{
		if (!on_main() || phase_slot < 0 || depth != phase_slot + 1 || depth_overflow)
			return;
		s64 t = now();
		int q = seq_pos;
		while (q < n_seq && phase_seq[q] != p)
			q++;
		if (q == seq_pos)
			pop(t);
		else
		{
			depth--;
			int i = find_or_add(phase_names[p], current());
			if (i >= 0)
			{
				sections[i].ticks += t - stack_t0[depth];
				sections[i].lua += lua_main_ticks - stack_lua0[depth];
				sections[i].count++;
			}
		}
		open_phase(q < n_seq ? q + 1 : seq_pos);
	}

	// Per-frame section with the frame's phases as children; it stays open until the next frame begins ("other" = message pump)
	void open_auto(LPCSTR name)
	{
		if (depth || auto_open)
			return;
		push(name, now());
		auto_open = true;
		open_phase(0);
	}

	void close_auto()
	{
		if (!auto_open)
			return;
		auto_open = false;
		phase_slot = -1;
		s64 t = now();
		while (depth || depth_overflow)
			pop(t);
	}

	void begin_timeline(s64 t, LPCSTR k)
	{
		gen = ++gen_counter;
		if (!gen)
			gen = ++gen_counter;
		active = frames_on = true;
		kind = k;
		t_start = last_top_end = t;
		startup = load_started = in_frames = key_waiting = finish_after_frame = auto_open = false;
		frame_rest = nullptr;
		previous[0] = 0;
		n_sections = dropped = depth = depth_overflow = 0;
		phase_slot = -1;
		mcp_perf::phase_listener = on_phase;
		std::lock_guard<std::mutex> g(async_lock);
		n_async = 0;
	}

	void end_timeline()
	{
		active = false;
		gen = 0;
		depth = depth_overflow = 0;
		phase_slot = -1;
		startup = auto_open = false;
		mcp_perf::phase_listener = nullptr;
		frames_on = lua_running || lua_pending;
	}

	void emit(const xr_string& j)
	{
		if (emitter)
			emitter(j.c_str());
		else
			pending_report = j;
	}

	// Appends the Lua profile to a report without its closing brace and emits it (safe point)
	void complete_with_lua(xr_string& j)
	{
		xr_string lj;
		xr_vector<xr_string> lines;
		if (lua_running && lua.report)
			lua.report(lua_top, lj, lines);
		for (const xr_string& l : lines)
			Msg("[load_timeline]   %s", l.c_str());
		j += ",\"lua_profile\":" + (lj.empty() ? xr_string("null") : lj) + "}";
		emit(j);
	}

	void drop(LPCSTR reason, bool safe)
	{
		Msg("[load_timeline] %s timeline dropped: %s (after %.1f ms)", kind, reason, ms(now() - t_start));
		end_timeline();
		if (!safe)
			lua_restart = true;
	}

	xr_string js(LPCSTR s) { return s && *s ? mcp::to_json_string(s) : xr_string("null"); }
	xr_string num(double v)
	{
		string64 b;
		xr_sprintf(b, "%.1f", v);
		return b;
	}
	xr_string inum(s64 v)
	{
		string64 b;
		xr_sprintf(b, "%lld", v);
		return b;
	}

	// Log line + JSON entry of section i, then its children (depth-first, first-seen order)
	void report_section(int i, int level, xr_string& j, bool& first)
	{
		const section& s = sections[i];
		if (!s.count)
			return; // an expected frame phase the frames never reached
		string64 extra = "";
		if (s.lua * 20000 >= qpf) // >= 0.05 ms
			xr_sprintf(extra, " (lua %.1f ms)", ms(s.lua));
		if (s.count > 1)
			Msg("[load_timeline] %*s%s %.1f ms%s (x%u)", level * 2, "", s.name, ms(s.ticks), extra, s.count);
		else
			Msg("[load_timeline] %*s%s %.1f ms%s", level * 2, "", s.name, ms(s.ticks), extra);
		j += first ? "{" : ",{";
		first = false;
		j += "\"name\":" + js(s.name) + ",\"parent\":" + (s.parent >= 0 ? js(sections[s.parent].name) : xr_string("null")) +
			",\"depth\":" + inum(level - 1) + ",\"ms\":" + num(ms(s.ticks)) + ",\"lua_ms\":" + num(ms(s.lua)) + ",\"count\":" + inum(s.count) + "}";
		for (int c = i + 1; c < n_sections; c++)
			if (sections[c].parent == i)
				report_section(c, level + 1, j, first);
	}

	// safe: on_idle boundary (the Lua profile can be read now); else it is added at the next safe point
	void finish(LPCSTR end, bool safe)
	{
		s64 t = now();
		while (depth || depth_overflow)
			pop(t);
		s64 total = t - t_start, top = 0, top_lua = 0;
		for (int i = 0; i < n_sections; i++)
			if (sections[i].parent == top_level)
			{
				top += sections[i].ticks;
				top_lua += sections[i].lua;
			}

		shared_str level_name;
		if (!startup && g_pGameLevel)
			level_name = g_pGameLevel->name();
		LPCSTR level = level_name.size() ? level_name.c_str() : nullptr;

		if (startup)
			Msg("[load_timeline] startup (until %s): total %.1f ms", end, ms(total));
		else
			Msg("[load_timeline] %s %s (from %s%s%s): total %.1f ms", kind, level ? level : "?", previous[0] ? previous : "-",
				end ? ", until " : "", end ? end : "", ms(total));

		xr_string j = "{\"kind\":" + js(kind) + ",\"level\":" + js(level) + ",\"previous\":" + js(previous);
		if (end)
			j += ",\"end\":" + js(end);
		j += ",\"total_ms\":" + num(ms(total)) + ",\"sections\":[";
		bool first = true;
		for (int i = 0; i < n_sections; i++)
			if (sections[i].parent == top_level)
				report_section(i, 1, j, first);
		Msg("[load_timeline]   other %.1f ms", ms(total - top));
		j += xr_string(first ? "" : ",") + "{\"name\":\"other\",\"parent\":null,\"depth\":0,\"ms\":" + num(ms(total - top)) + ",\"count\":1}]";

		j += ",\"async\":[";
		{
			std::lock_guard<std::mutex> g(async_lock);
			for (int i = 0; i < n_async; i++)
			{
				const async_item& a = asyncs[i];
				Msg("[load_timeline]   async (own thread, not in total) %s%s%s %.1f ms", a.parent ? a.parent : "", a.parent ? "/" : "", a.name, ms(a.ticks));
				j += xr_string(i ? "," : "") + "{\"name\":" + js(a.name) + ",\"parent\":" + js(a.parent) + ",\"ms\":" + num(ms(a.ticks)) +
					",\"count\":" + inum(a.count) + "}";
			}
		}
		j += "]";
		if (dropped)
		{
			Msg("[load_timeline]   %d sections not recorded (table full)", dropped);
			j += ",\"dropped_sections\":" + inum(dropped);
		}
		j += ",\"lua_ms\":" + num(ms(top_lua));

		end_timeline();
		if (!lua_running)
		{
			j += ",\"lua_profile\":null}";
			emit(j);
		}
		else if (safe)
			complete_with_lua(j);
		else
		{
			pending_json = j;
			lua_pending = frames_on = true;
			lua_restart = true;
		}
	}

	// At a safe point: attach a pending Lua profile, (re)start the sampler for a running timeline, stop it after one
	void lua_safe()
	{
		if (lua_pending)
		{
			lua_pending = false;
			complete_with_lua(pending_json);
			pending_json.clear();
		}
		if (lua.start)
		{
			if (lua_restart && lua_running && active)
				lua.start();
			if (active && !lua_running)
			{
				lua.start();
				lua_running = true;
			}
			else if (!active && lua_running)
			{
				lua.stop();
				lua_running = false;
			}
		}
		lua_restart = false;
		frames_on = active || lua_running || lua_pending;
	}
}

void startup_begin(LPCSTR cmd_line)
{
	main_tid = GetCurrentThreadId();
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	qpf = f.QuadPart ? f.QuadPart : 1;
	if (!cmd_line || !strstr(cmd_line, "-mcp_port"))
		return;
	enabled = true;

	// Start = process creation (FILETIME, 100 ns) mapped onto QPC through the current wall clock
	s64 t = now(), before = 0;
	FILETIME created, exited, kernel, user, wall;
	if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
	{
		typedef void (WINAPI* precise_fn)(LPFILETIME);
		precise_fn precise = (precise_fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetSystemTimePreciseAsFileTime");
		if (precise)
			precise(&wall);
		else
			GetSystemTimeAsFileTime(&wall);
		s64 d = s64((u64(wall.dwHighDateTime) << 32 | wall.dwLowDateTime) - (u64(created.dwHighDateTime) << 32 | created.dwLowDateTime));
		if (d > 0)
			before = d * qpf / 10000000;
	}
	begin_timeline(t - before, "startup");
	startup = true;
	if (before)
		add_impl("process_start_to_winmain", before);
}

void core_ready(bool mcp)
{
	if (mcp == enabled)
		return;
	enabled = mcp;
	if (!mcp)
		end_timeline();
}

void request_impl(LPCSTR k, bool starting)
{
	if (!on_main())
	{
		s64 none = 0;
		if (worker_request.compare_exchange_strong(none, now()))
			worker_kind = k;
		return;
	}

	s64 t = now();
	if (startup)
	{
		if (!starting)
		{
			pending_kind = k; // -start runs its console command before the device exists
			return;
		}
		finish("level_load", false);
	}

	s64 wt = worker_request.exchange(0);
	if (wt && ms(t - wt) >= request_timeout_ms)
		wt = 0;
	// A new load while the previous one has not reached its first playable frame (new game: fake_start changes level at once)
	if (active && in_frames)
		finish("next_load", false);
	if (!active)
	{
		begin_timeline(wt ? wt : t, wt ? worker_kind.load() : pending_kind ? pending_kind : k);
		frame_rest = wt ? nullptr : "request_frame_rest";
	}
	pending_kind = nullptr;
	if (!previous[0] && g_pGameLevel && g_pGameLevel->name().size())
		xr_strcpy(previous, g_pGameLevel->name().c_str());
	if (starting && !load_started)
	{
		load_started = true;
		frame_rest = "load_start_frame_rest";
		close_auto(); // the frame's frames_until_load_start section ends here
		last_top_end = now();
	}
}

u32 begin_impl(LPCSTR name, s64& t0, LPCSTR& prev_async, int& slot)
{
	u32 g = gen;
	if (!g)
		return 0;
	t0 = now();
	if (on_main())
	{
		slot = push(name, t0) ? depth - 1 : -2;
		if (slot == -2)
			return g; // depth overflow: popped by the matching end
	}
	else
	{
		prev_async = tl_async;
		tl_async = name;
	}
	return g;
}

void end_impl(u32 g, LPCSTR name, s64 t0, LPCSTR prev_async, int slot)
{
	s64 t = now();
	if (on_main())
	{
		// A section the timeline already closed (finish, or a load that began inside it) is not closed again
		if (g == gen && (slot == -2 ? depth_overflow > 0 : depth == slot + 1))
			pop(t);
		return;
	}
	tl_async = prev_async;
	std::lock_guard<std::mutex> lg(async_lock);
	if (g != gen)
		return;
	int i = 0;
	while (i < n_async && (xr_strcmp(asyncs[i].name, name) || xr_strcmp(asyncs[i].parent ? asyncs[i].parent : "", prev_async ? prev_async : "")))
		i++;
	if (i == n_async)
	{
		if (n_async == max_async)
			return;
		asyncs[n_async++] = { name, prev_async, 0, 0 };
	}
	asyncs[i].ticks += t - t0;
	asyncs[i].count++;
}

void add_impl(LPCSTR name, s64 ticks, LPCSTR parent)
{
	if (!gen || !on_main())
		return;
	int i = find_or_add(name, parent ? find_or_add(parent, current()) : current());
	if (i >= 0)
	{
		sections[i].ticks += ticks;
		sections[i].count++;
	}
}

void key_wait_impl(bool on)
{
	if (on_main())
		key_waiting = on;
}

void frame_impl(bool begin)
{
	if (!on_main())
		return;
	if (!begin)
	{
		if (gen)
		{
			s64 t = now();
			if (auto_open)
				close_phase(t);
			if (startup && IsMainMenuActive() && Device.dwRenderedFrames != rendered_at_begin)
				finish("main_menu", true);
			else if (!startup && finish_after_frame)
				finish(nullptr, true);
			else
			{
				// The frame in which the timeline was requested / the load began: what ran after its last section (rest of FrameMove, render, present)
				if (frame_rest && !depth && !auto_open)
					add_impl(frame_rest, t - last_top_end);
				frame_rest = nullptr;
				if (auto_open && push("other", t))
					phase_slot = -1;
			}
		}
		lua_safe();
		return;
	}

	lua_safe();
	if (!gen)
		return;
	close_auto();
	frame_rest = nullptr;
	double elapsed = ms(now() - t_start);
	rendered_at_begin = Device.dwRenderedFrames;
	if (!startup && elapsed > max_timeline_ms)
	{
		drop("no playable frame within 15 min", true);
		lua_safe();
		return;
	}
	if (!g_loading_events.empty())
		return;
	if (startup)
	{
		open_auto("frames_to_main_menu");
		return;
	}
	if (!load_started)
	{
		if (elapsed > request_timeout_ms)
		{
			drop("the requested load did not start", true);
			lua_safe();
			return;
		}
		open_auto("frames_until_load_start");
		return;
	}
	if (!g_pGameLevel)
	{
		drop("the load ended without a level", true);
		lua_safe();
		return;
	}
	in_frames = true;
	if (Device.dwPrecacheFrame)
		open_auto("precache_frames");
	else if (key_waiting)
		open_auto("wait_key_press");
	else if (load_screen_renderer.IsActive() || !g_pGameLevel->CurrentEntity())
		open_auto("first_frames");
	else
	{
		// Loading screen gone and the actor spawned (its first updates ran in the frames before)
		open_auto("first_playable_frame");
		finish_after_frame = true;
	}
}

void set_emitter(void (*emit)(LPCSTR data_json))
{
	emitter = emit;
	if (emitter && !pending_report.empty())
	{
		emitter(pending_report.c_str());
		pending_report.clear();
	}
}

void safe_point()
{
	if (enabled && on_main())
		lua_safe();
}
}
