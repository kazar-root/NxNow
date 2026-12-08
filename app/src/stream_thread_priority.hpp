#pragma once

// Phones and TVs: the streaming threads ahead of the system's background
// work. A network read that comes late lets the socket overflow, and the
// packets lost then cost a whole picture. Switch and desktop: unchanged.

#if defined(__ANDROID__)
#include <sys/resource.h>
#include <unistd.h>
#elif defined(PLATFORM_IOS)
#include <pthread/qos.h>
#endif

namespace nxnow
{

enum class StreamThread
{
    Network,
    Video,
};

// For the calling thread. True when the system accepted it.
inline bool RaiseStreamThreadPriority(StreamThread thread)
{
#if defined(__ANDROID__)
    // Android's own levels: -10 for video, -8 for display.
    const int nice = thread == StreamThread::Network ? -10 : -8;
    return setpriority(PRIO_PROCESS, static_cast<id_t>(gettid()), nice) == 0;
#elif defined(PLATFORM_IOS)
    (void)thread;
    return pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0) == 0;
#else
    (void)thread;
    return false;
#endif
}

} // namespace nxnow
