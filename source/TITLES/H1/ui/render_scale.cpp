#include "TITLES/H1/includes.hpp"

static constexpr size_t SCENE_ASPECT = 0x20;
static constexpr uint32_t EVENT_BIT = 1;

struct render_step_t
{
    const char* name;
    uintptr_t   start;
    uintptr_t   end;
    hook_mid_t  enter;
};

extern "C" void h1_render_block_enter(uintptr_t start, uintptr_t frame_buffer_image, uintptr_t image_progs);
extern "C" void h1_render_block_leave();

asm(R"(
    .text
    .local h1_render_block_stack
    .comm h1_render_block_stack, 8, 8
    .globl h1_render_block_enter
    .type h1_render_block_enter, @function
h1_render_block_enter:
    pushq %rbp
    movq %rsp, %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    subq $8, %rsp
    movq %rsp, h1_render_block_stack(%rip)
    movq %rdi, %r11
    andq $-32, %rsp
    subq $0x200, %rsp
    movq %rsp, %rdi
    movl $64, %ecx
    xorl %eax, %eax
    cld
    rep stosq
    movq %rsi, %rbx
    movq %rdx, %r15
    movl $16, %esi
    jmpq *%r11

    .globl h1_render_block_leave
    .type h1_render_block_leave, @function
h1_render_block_leave:
    vzeroupper
    movq h1_render_block_stack(%rip), %rsp
    addq $8, %rsp
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbx
    popq %rbp
    ret
)");

static bool g_rebuilding = false;

template <int Step>
static uintptr_t enter_step(hook_context_t*)
{
    iw_render_step_begin(Step);
    return 0;
}

static uintptr_t leave_step(hook_context_t*)
{
    iw_render_step_end();
    return g_rebuilding ? (uintptr_t)h1_render_block_leave : 0;
}

static const render_step_t STEPS[] = {
    { "R_Init_sceneTargets", h1_addr::drawing::R_Init_sceneTargets, h1_addr::drawing::R_Init_sceneTargetsEnd, enter_step<0> },
    { "R_Init_tileOcclusion", h1_addr::drawing::R_Init_tileOcclusion, h1_addr::drawing::R_Init_tileOcclusionEnd, enter_step<1> },
    { "R_Init_hemiAO", h1_addr::drawing::R_Init_hemiAO, h1_addr::drawing::R_Init_hemiAOEnd, enter_step<2> }
};
static constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));

static bool install_steps()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (const render_step_t& step : STEPS)
        if (!hook_mid(step.name, base + step.start, step.enter) || !hook_mid(step.name, base + step.end, leave_step))
            return false;

    return true;
}

static void set_aspect(uintptr_t sizes, float width, float height)
{
    *(float*)(sizes + SCENE_ASPECT) = width / height;
}

static void wait_event(uintptr_t event, uintptr_t manual)
{
    const uint32_t mode = *(const int32_t*)manual ? SCE_KERNEL_EVF_WAITMODE_AND : SCE_KERNEL_EVF_WAITMODE_AND | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL;

    sceKernelWaitEventFlag(*(const SceKernelEventFlag*)event, EVENT_BIT, mode, nullptr, nullptr);
}

static bool hold_renderer()
{
    using namespace h1_addr::drawing;

    const uintptr_t base = (uintptr_t)get_base_address();
    volatile bool* const owned = (volatile bool*)(base + haveThreadOwnership);
    volatile int32_t* const waiters = (volatile int32_t*)(base + rendererWaiters);

    if (*owned || !*(const volatile bool*)(base + startedRenderThread) || scePthreadSelf() == *(const ScePthread*)(base + renderThread))
        return false;

    wait_event(base + renderCompletedEvent, base + renderCompletedEventManual);
    sceKernelClearEventFlag(*(const SceKernelEventFlag*)(base + rendererRunningEvent), 0);
    sceKernelSetEventFlag(*(const SceKernelEventFlag*)(base + wakeRendererEvent), EVENT_BIT);
    wait_event(base + renderPausedEvent, base + renderPausedEventManual);

    *owned = true;
    __sync_add_and_fetch(waiters, 1);
    scePthreadMutexLock((ScePthreadMutex*)(base + rendererMutex));
    *(volatile ScePthread*)(base + rendererOwner) = scePthreadSelf();
    __sync_sub_and_fetch(waiters, 1);

    return true;
}

static void rebuild_targets()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    g_rebuilding = true;

    for (const render_step_t& step : STEPS)
        h1_render_block_enter(base + step.start, base + h1_addr::drawing::frameBufferImage, base + h1_addr::drawing::imageProgs);

    g_rebuilding = false;
}

static void release_renderer()
{
    using namespace h1_addr::drawing;

    const uintptr_t base = (uintptr_t)get_base_address();

    *(volatile ScePthread*)(base + rendererOwner) = nullptr;
    scePthreadMutexUnlock((ScePthreadMutex*)(base + rendererMutex));
    sceKernelSetEventFlag(*(const SceKernelEventFlag*)(base + rendererRunningEvent), EVENT_BIT);
    *(volatile bool*)(base + haveThreadOwnership) = false;
}

static const iw_render_size_t RENDER_SIZE = {
    .R_SetRenderSize = h1_addr::drawing::R_SetRenderSize,
    .mode_size = h1_addr::drawing::renderModeSize,
    .size = h1_addr::drawing::renderSize,
    .client_size = h1_addr::drawing::clientRenderSize,
    .shared_depth = h1_addr::drawing::sharedDepthTarget,
    .luminance_passes = h1_addr::drawing::luminancePasses,
    .remote_updates = h1_addr::drawing::remoteScreenUpdateNesting,
    .steps = STEP_COUNT,
    .install = install_steps,
    .set_aspect = set_aspect,
    .hold = hold_renderer,
    .rebuild = rebuild_targets,
    .release = release_renderer
};

bool h1_render_scale_install()
{
    return iw_render_scale_install(&RENDER_SIZE);
}
