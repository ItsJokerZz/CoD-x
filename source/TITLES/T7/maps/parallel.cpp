#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/parallel.hpp"

static constexpr int HELPERS = 5;
static constexpr size_t HELPER_STACK = 64 * 1024;
static constexpr size_t HELPER_STACK_ALIGN = 16 * 1024;
static constexpr size_t PARTS_PER_THREAD = 4;
static constexpr size_t BYTES_MIN = 2ull * 1024 * 1024;
static constexpr size_t COPY_STEP = 256ull * 1024;

struct parallel_job_t
{
    parallel_part_t part;
    void*           context;
    size_t          count;
    size_t          step;
    volatile size_t next;
};

struct copy_job_t
{
    uint8_t*       out;
    const uint8_t* in;
    size_t         size;
};

static uint8_t g_helper_stacks[HELPERS][HELPER_STACK] __attribute__((aligned(HELPER_STACK_ALIGN)));
static parallel_job_t g_job = {};
static volatile int g_busy = 0;

static void run_parts(parallel_job_t* job)
{
    for (;;)
    {
        const size_t begin = __sync_fetch_and_add(&job->next, job->step);

        if (begin >= job->count)
            return;

        job->part(job->context, begin, job->count - begin < job->step ? job->count : begin + job->step);
    }
}

static void* helper(void*)
{
    run_parts(&g_job);

    return nullptr;
}

void parallel_parts(size_t count, size_t bytes, parallel_part_t part, void* context)
{
    if (count < 2 || bytes < BYTES_MIN || __sync_lock_test_and_set(&g_busy, 1))
    {
        part(context, 0, count);
        return;
    }

    const size_t step = count / ((HELPERS + 1) * PARTS_PER_THREAD);

    g_job.part = part;
    g_job.context = context;
    g_job.count = count;
    g_job.step = step ? step : 1;
    g_job.next = 0;
    __sync_synchronize();

    ScePthread threads[HELPERS];
    int started = 0;

    while (started < HELPERS && thread_start_background(&threads[started], helper, "codx_parallel", g_helper_stacks[started], HELPER_STACK))
        ++started;

    run_parts(&g_job);

    for (int i = 0; i < started; ++i)
        scePthreadJoin(threads[i], nullptr);

    __sync_lock_release(&g_busy);
}

static size_t steps_of(size_t size)
{
    return (size + COPY_STEP - 1) / COPY_STEP;
}

static size_t bytes_until(const copy_job_t* job, size_t step)
{
    return step * COPY_STEP < job->size ? step * COPY_STEP : job->size;
}

static void copy_part(void* context, size_t begin, size_t end)
{
    const copy_job_t* const job = (const copy_job_t*)context;
    const size_t at = bytes_until(job, begin);

    memcpy(job->out + at, job->in + at, bytes_until(job, end) - at);
}

static void gpu_part(void* context, size_t begin, size_t end)
{
    const copy_job_t* const job = (const copy_job_t*)context;
    const size_t at = bytes_until(job, begin);

    copy_from_gpu(job->out + at, job->in + at, bytes_until(job, end) - at);
}

static void zero_part(void* context, size_t begin, size_t end)
{
    const copy_job_t* const job = (const copy_job_t*)context;
    const size_t at = bytes_until(job, begin);

    memset(job->out + at, 0, bytes_until(job, end) - at);
}

void parallel_copy(void* destination, const void* source, size_t size)
{
    copy_job_t job = { (uint8_t*)destination, (const uint8_t*)source, size };

    parallel_parts(steps_of(size), size, copy_part, &job);
}

void parallel_copy_from_gpu(void* destination, const void* source, size_t size)
{
    copy_job_t job = { (uint8_t*)destination, (const uint8_t*)source, size };

    parallel_parts(steps_of(size), size, gpu_part, &job);
}

void parallel_zero(void* destination, size_t size)
{
    copy_job_t job = { (uint8_t*)destination, nullptr, size };

    parallel_parts(steps_of(size), size, zero_part, &job);
}
