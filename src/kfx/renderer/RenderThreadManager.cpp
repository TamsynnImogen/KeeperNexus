#include "pre_inc.h"
#include "kfx/renderer/RenderThreadManager.h"
#include "kfx/renderer/RendererThread.h"
#include "kfx/profiling/KfxProfiling.h"
#include "kfx/rust_bridge.h"
#include "globals.h"
#include <system_error>
#include "post_inc.h"

thread_local bool g_on_render_thread = false;

RenderThreadManager::~RenderThreadManager()
{
    Stop();
}

bool RenderThreadManager::Start(Fn init_fn, WorkFn work_fn, Fn present_fn, Fn cleanup_fn)
{
    if (m_handoff != nullptr)
        return true;

    m_handoff = kfx_frame_handoff_new();
    try
    {
        m_thread = std::thread(
            &RenderThreadManager::ThreadProc, this,
            std::move(init_fn), std::move(work_fn), std::move(present_fn), std::move(cleanup_fn));
    }
    catch (const std::system_error& error)
    {
        ERRORLOG("Could not start the render thread: %s", error.what());
        kfx_frame_handoff_free(m_handoff);
        m_handoff = nullptr;
        return false;
    }
    kfx_frame_handoff_wait_initialized(m_handoff);
    return true;
}

void RenderThreadManager::WaitForCompletion()
{
    KFX_ZONE_COLOR("RenderThreadManager::WaitForCompletion", KFX_COLOR_SIMULATION);
    if (m_handoff != nullptr)
        kfx_frame_handoff_wait_idle(m_handoff);
}

bool RenderThreadManager::IsWorkDone() const
{
    return m_handoff == nullptr || kfx_frame_handoff_is_idle(m_handoff);
}

void RenderThreadManager::Signal(int frame_slot)
{
    if (m_handoff == nullptr || !kfx_frame_handoff_submit(m_handoff, frame_slot))
        ERRORLOG("Could not submit render frame slot %d", frame_slot);
}

void RenderThreadManager::Stop()
{
    if (m_handoff == nullptr)
        return;
    kfx_frame_handoff_stop(m_handoff);
    m_thread.join();
    kfx_frame_handoff_free(m_handoff);
    m_handoff = nullptr;
}

void RenderThreadManager::ThreadProc(Fn init_fn, WorkFn work_fn, Fn present_fn, Fn cleanup_fn)
{
    g_on_render_thread = true;
    RendererThread_RegisterRenderThread();
    init_fn();
    kfx_frame_handoff_initialized(m_handoff);

    for (int slot = kfx_frame_handoff_take(m_handoff); slot >= 0; slot = kfx_frame_handoff_take(m_handoff))
    {
        {
            KFX_ZONE_COLOR("RenderThreadManager::work_fn", KFX_COLOR_RENDER_CPU);
            work_fn(slot);
        }
        kfx_frame_handoff_finish(m_handoff);
        present_fn();
    }

    cleanup_fn();
}
