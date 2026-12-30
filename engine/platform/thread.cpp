#include "platform/thread.h"

#include "base/check.h"

#include <pthread.h>
#include <sys/time.h>
#include <time.h>

#if defined(__APPLE__)
#include <dlfcn.h>
#endif

namespace mh::platform {

namespace {

static_assert(sizeof(pthread_mutex_t) <= sizeof(detail::NativeStorage));
static_assert(alignof(pthread_mutex_t) <= alignof(detail::NativeStorage));
static_assert(sizeof(pthread_cond_t) <= sizeof(detail::NativeStorage));
static_assert(alignof(pthread_cond_t) <= alignof(detail::NativeStorage));
static_assert(sizeof(pthread_t) <= sizeof(detail::NativeStorage));
static_assert(alignof(pthread_t) <= alignof(detail::NativeStorage));

template <typename Native>
Native& native(detail::NativeStorage& storage)
{
    return *reinterpret_cast<Native*>(storage.bytes);
}

void nameCurrentThread(const char* name)
{
    if (!name)
        return;
#if defined(__APPLE__)
    using SetName = int (*)(const char*);
    SetName setName = reinterpret_cast<SetName>(dlsym(RTLD_DEFAULT, "pthread_setname_np"));
    if (setName)
        setName(name);
#else
    char truncated[16];
    usize index = 0;
    while (index < 15 && name[index]) {
        truncated[index] = name[index];
        ++index;
    }
    truncated[index] = '\0';
    pthread_setname_np(pthread_self(), truncated);
#endif
}

}

Mutex::Mutex()
{
    MH_CHECK(pthread_mutex_init(&native<pthread_mutex_t>(m_native), nullptr) == 0);
}

Mutex::~Mutex()
{
    pthread_mutex_destroy(&native<pthread_mutex_t>(m_native));
}

void Mutex::lock()
{
    pthread_mutex_lock(&native<pthread_mutex_t>(m_native));
}

void Mutex::unlock()
{
    pthread_mutex_unlock(&native<pthread_mutex_t>(m_native));
}

ConditionVariable::ConditionVariable()
{
    MH_CHECK(pthread_cond_init(&native<pthread_cond_t>(m_native), nullptr) == 0);
}

ConditionVariable::~ConditionVariable()
{
    pthread_cond_destroy(&native<pthread_cond_t>(m_native));
}

void ConditionVariable::wait(Mutex& mutex)
{
    pthread_cond_wait(&native<pthread_cond_t>(m_native), &native<pthread_mutex_t>(mutex.m_native));
}

bool ConditionVariable::waitFor(Mutex& mutex, u32 milliseconds)
{
    timeval now;
    gettimeofday(&now, nullptr);
    u64 nanoseconds = static_cast<u64>(now.tv_usec) * 1000u + static_cast<u64>(milliseconds % 1000) * 1000000u;
    timespec deadline;
    deadline.tv_sec = now.tv_sec + static_cast<time_t>(milliseconds / 1000) + static_cast<time_t>(nanoseconds / 1000000000u);
    deadline.tv_nsec = static_cast<long>(nanoseconds % 1000000000u);
    return pthread_cond_timedwait(&native<pthread_cond_t>(m_native), &native<pthread_mutex_t>(mutex.m_native), &deadline) == 0;
}

void ConditionVariable::signal()
{
    pthread_cond_signal(&native<pthread_cond_t>(m_native));
}

void ConditionVariable::broadcast()
{
    pthread_cond_broadcast(&native<pthread_cond_t>(m_native));
}

Thread::~Thread()
{
    MH_CHECK(!m_started);
}

void* Thread::trampoline(void* self)
{
    Thread* thread = static_cast<Thread*>(self);
    nameCurrentThread(thread->m_name);
    thread->m_entry(thread->m_context);
    return nullptr;
}

bool Thread::start(Entry entry, void* context, usize stackSize, const char* name)
{
    MH_CHECK(!m_started);
    if (!entry)
        return false;
    m_entry = entry;
    m_context = context;
    m_name = name;
    pthread_attr_t attributes;
    if (pthread_attr_init(&attributes) != 0)
        return false;
    if (stackSize && pthread_attr_setstacksize(&attributes, stackSize) != 0) {
        pthread_attr_destroy(&attributes);
        return false;
    }
    bool created = pthread_create(&native<pthread_t>(m_native), &attributes, &trampoline, this) == 0;
    pthread_attr_destroy(&attributes);
    m_started = created;
    return created;
}

void Thread::join()
{
    if (!m_started)
        return;
    MH_CHECK(pthread_join(native<pthread_t>(m_native), nullptr) == 0);
    m_started = false;
}

}
