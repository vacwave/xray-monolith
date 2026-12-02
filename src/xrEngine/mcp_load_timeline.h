#pragma once

// MCP load timelines (-mcp_port only): startup (process creation -> first rendered main-menu frame) and every level load
// (request -> first playable frame) as main-thread sections, logged as "[load_timeline]" and sent as game event load_timeline.
// With no timeline being measured every hook is one flag test.
namespace mcp_load_timeline
{
	ENGINE_API extern bool enabled; // MCP mode
	ENGINE_API extern bool active; // a timeline is being measured
	ENGINE_API extern bool frames_on; // on_idle hooks needed: a timeline or its Lua profile is in progress

	// WinMain entry: starts the startup timeline when the command line has -mcp_port
	void startup_begin(LPCSTR cmd_line);
	// After Core._initialize: final MCP switch (commandline.txt can add params)
	void core_ready(bool mcp);

	// A level load was requested (any thread); starting: the load itself begins now (main thread, before the old level unloads)
	ENGINE_API void request_impl(LPCSTR kind, bool starting);
	inline void request(LPCSTR kind) { if (enabled) request_impl(kind, false); }
	inline void load_begin(LPCSTR kind) { if (enabled) request_impl(kind, true); }

	// Section; a nested scope gets the enclosing one as parent. Off the main thread it is timed as async work (reported apart)
	ENGINE_API u32 begin_impl(LPCSTR name, s64& t0, LPCSTR& prev_async, int& slot);
	ENGINE_API void end_impl(u32 gen, LPCSTR name, s64 t0, LPCSTR prev_async, int slot);
	struct scope
	{
		LPCSTR name, prev;
		s64 t0;
		int slot; // stack index on the main thread; a section closed early by the timeline is not closed again
		u32 gen;
		scope(LPCSTR n) : name(n), prev(nullptr), t0(0), slot(-1), gen(active ? begin_impl(n, t0, prev, slot) : 0) {}
		~scope() { close(); }
		// Ends the section before the end of the C++ scope
		void close() { if (gen) end_impl(gen, name, t0, prev, slot); gen = 0; }
	};
	// Finished child of the current section (or of its child parent), measured elsewhere (QPC ticks)
	ENGINE_API void add_impl(LPCSTR name, s64 ticks, LPCSTR parent = nullptr);
	inline void add(LPCSTR name, s64 ticks, LPCSTR parent = nullptr) { if (active) add_impl(name, ticks, parent); }

	// "Press any key" prompt shown / dismissed
	ENGINE_API void key_wait_impl(bool on);
	inline void key_wait(bool on) { if (active) key_wait_impl(on); }

	// CRenderDevice::on_idle begin (before the loading early-out) and end
	ENGINE_API void frame_impl(bool begin);
	inline void frame_begin() { if (frames_on) frame_impl(true); }
	inline void frame_end() { if (frames_on) frame_impl(false); }

	// Set by xrGame: emits game event load_timeline (data = JSON object); a report made earlier is sent then
	ENGINE_API void set_emitter(void (*emit)(LPCSTR data_json));

	// Main-thread Lua time (outermost luabind entries, QPC ticks), added by xrGame's pcall hook while it is installed
	ENGINE_API extern s64 lua_main_ticks;
	// xrGame Lua sampler for the timeline; called only at safe points (main thread, no Lua running, no worker task in flight)
	struct lua_sampler
	{
		void (*start)(); // reset, install the pcall hook, sample the game Lua state
		void (*stop)();
		// "lua_profile" JSON object of the data since start; log = lines for the log block
		void (*report)(int top, xr_string& json, xr_vector<xr_string>& log);
	};
	ENGINE_API extern lua_sampler lua;
	// A safe point outside on_idle (xrGame: right after the sampler is registered at app start)
	ENGINE_API void safe_point();
}
