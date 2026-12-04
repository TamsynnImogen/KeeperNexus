#ifndef RENDERER_RENDERTHREADMANAGER_H
#define RENDERER_RENDERTHREADMANAGER_H

#include <functional>
#include <thread>

struct FrameHandoff;

extern thread_local bool g_on_render_thread;

class RenderThreadManager
{
public:
    using Fn = std::function<void()>;
    using WorkFn = std::function<void(int)>;

    RenderThreadManager() = default;
    ~RenderThreadManager();

    RenderThreadManager(const RenderThreadManager&)            = delete;
    RenderThreadManager& operator=(const RenderThreadManager&) = delete;

    /** Spawn the render thread and block until init_fn() completes. */
    bool Start(Fn init_fn, WorkFn work_fn, Fn present_fn, Fn cleanup_fn);

    void WaitForCompletion();
    bool IsWorkDone() const;

    /** Hand the selected frame slot to the render thread. */
    void Signal(int frame_slot);

    /** Signal quit, join, and reset so a future Start() works again. */
    void Stop();

    bool IsActive() const { return m_handoff != nullptr; }

private:
    void ThreadProc(Fn init_fn, WorkFn work_fn, Fn present_fn, Fn cleanup_fn);

    std::thread m_thread;
    FrameHandoff* m_handoff = nullptr;
};

#endif // RENDERER_RENDERTHREADMANAGER_H
