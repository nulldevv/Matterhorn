#pragma once

#include "base/compiler.h"

namespace mh::platform {

namespace detail {

struct NativeStorage {
    static constexpr usize kSize = 128;
    static constexpr usize kAlignment = 16;
    alignas(kAlignment) u8 bytes[kSize] {};
};

}

class Mutex {
public:
    Mutex();
    ~Mutex();

    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    void lock();
    void unlock();

private:
    friend class ConditionVariable;
    detail::NativeStorage m_native;
};

class MutexLocker {
public:
    explicit MutexLocker(Mutex& mutex)
        : m_mutex(mutex)
    {
        m_mutex.lock();
    }

    ~MutexLocker() { m_mutex.unlock(); }

    MutexLocker(const MutexLocker&) = delete;
    MutexLocker& operator=(const MutexLocker&) = delete;

private:
    Mutex& m_mutex;
};

class ConditionVariable {
public:
    ConditionVariable();
    ~ConditionVariable();

    ConditionVariable(const ConditionVariable&) = delete;
    ConditionVariable& operator=(const ConditionVariable&) = delete;

    void wait(Mutex& mutex);
    bool waitFor(Mutex& mutex, u32 milliseconds);
    void signal();
    void broadcast();

private:
    detail::NativeStorage m_native;
};

class Thread {
public:
    using Entry = void (*)(void* context);

    Thread() = default;
    ~Thread();

    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    bool start(Entry entry, void* context, usize stackSize, const char* name);
    void join();
    bool isRunning() const { return m_started; }

private:
    static void* trampoline(void* self);

    detail::NativeStorage m_native;
    Entry m_entry { nullptr };
    void* m_context { nullptr };
    const char* m_name { nullptr };
    bool m_started { false };
};

}
