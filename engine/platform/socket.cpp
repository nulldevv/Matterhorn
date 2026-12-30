#include "platform/socket.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <string.h>
#include <unistd.h>

namespace mh::platform {

namespace {

#if defined(MSG_NOSIGNAL)
constexpr int kSendFlags = MSG_NOSIGNAL;
#else
constexpr int kSendFlags = 0;
#endif

int nativeSocket(SocketHandle handle)
{
    return handle == kInvalidSocketHandle ? -1 : static_cast<int>(handle);
}

SocketHandle socketHandle(int descriptor)
{
    return descriptor < 0 ? kInvalidSocketHandle : static_cast<SocketHandle>(descriptor);
}

void closeDescriptor(int descriptor)
{
    ::close(descriptor);
}

sockaddr_storage nativeAddress(const SocketAddress& address, socklen_t& length)
{
    sockaddr_storage storage {};
    if (address.isIpv6()) {
        auto* native = reinterpret_cast<sockaddr_in6*>(&storage);
        native->sin6_family = AF_INET6;
#if defined(__APPLE__)
        native->sin6_len = sizeof(*native);
#endif
        native->sin6_port = htons(address.port());
        native->sin6_scope_id = address.scope();
        memcpy(&native->sin6_addr, address.addressBytes(), sizeof(native->sin6_addr));
        length = sizeof(*native);
    } else if (address.addressFamily() == AddressFamily::IPv4) {
        auto* native = reinterpret_cast<sockaddr_in*>(&storage);
        native->sin_family = AF_INET;
#if defined(__APPLE__)
        native->sin_len = sizeof(*native);
#endif
        native->sin_port = htons(address.port());
        memcpy(&native->sin_addr, address.addressBytes(), sizeof(native->sin_addr));
        length = sizeof(*native);
    } else {
        auto* native = reinterpret_cast<sockaddr*>(&storage);
        native->sa_family = AF_UNSPEC;
#if defined(__APPLE__)
        native->sa_len = sizeof(*native);
#endif
        length = sizeof(*native);
    }
    return storage;
}

}

bool SocketAddress::fromIPv4(const u8* address, u16 port, SocketAddress& result)
{
    if (!address)
        return false;
    result = {};
    result.m_family = AddressFamily::IPv4;
    memcpy(result.m_address, address, 4);
    result.m_port = port;
    return true;
}

bool SocketAddress::fromIPv6(const u8* address, u16 port, u32 scope, SocketAddress& result)
{
    if (!address)
        return false;
    result = {};
    result.m_family = AddressFamily::IPv6;
    memcpy(result.m_address, address, 16);
    result.m_port = port;
    result.m_scope = scope;
    return true;
}

usize SocketAddress::format(char* output, usize capacity) const
{
    if (!capacity)
        return 0;
    const int family = isIpv6() ? AF_INET6 : (m_family == AddressFamily::IPv4 ? AF_INET : AF_UNSPEC);
    if (!inet_ntop(family, m_address, output, static_cast<socklen_t>(capacity))) {
        output[0] = '\0';
        return 0;
    }
    return strlen(output);
}

bool setNonBlocking(SocketHandle handle)
{
    int descriptor = nativeSocket(handle);
    int flags = fcntl(descriptor, F_GETFL, 0);
    if (flags < 0)
        return false;
    return fcntl(descriptor, F_SETFL, flags | O_NONBLOCK) == 0;
}

TcpSocket::~TcpSocket()
{
    close();
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept
{
    if (this != &other) {
        close();
        m_handle = other.m_handle;
        other.m_handle = kInvalidSocketHandle;
    }
    return *this;
}

int TcpSocket::beginConnect(const SocketAddress& address)
{
    close();
    int family = address.isIpv6() ? AF_INET6 : (address.addressFamily() == AddressFamily::IPv4 ? AF_INET : AF_UNSPEC);
    int descriptor = socket(family, SOCK_STREAM, IPPROTO_TCP);
    if (descriptor < 0)
        return errno;
    SocketHandle handle = socketHandle(descriptor);
    if (!setNonBlocking(handle)) {
        int error = errno;
        closeDescriptor(descriptor);
        return error;
    }
    fcntl(descriptor, F_SETFD, FD_CLOEXEC);
    int enabled = 1;
    setsockopt(descriptor, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof(enabled));
#if defined(SO_NOSIGPIPE)
    setsockopt(descriptor, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
#endif
    socklen_t addressLength = 0;
    sockaddr_storage native = nativeAddress(address, addressLength);
    int result;
    do {
        result = ::connect(descriptor, reinterpret_cast<const sockaddr*>(&native), addressLength);
    } while (result < 0 && errno == EINTR);
    if (result < 0 && errno != EINPROGRESS) {
        int error = errno;
        closeDescriptor(descriptor);
        return error;
    }
    m_handle = handle;
    return 0;
}

int TcpSocket::finishConnect()
{
    int descriptor = nativeSocket(m_handle);
    int error = 0;
    socklen_t length = sizeof(error);
    if (getsockopt(descriptor, SOL_SOCKET, SO_ERROR, &error, &length) < 0)
        return errno;
    return error;
}

IoResult TcpSocket::read(void* buffer, usize capacity)
{
    int descriptor = nativeSocket(m_handle);
    while (true) {
        ssize_t got = ::recv(descriptor, buffer, capacity, 0);
        if (got > 0)
            return IoResult { IoStatus::Done, static_cast<usize>(got), 0 };
        if (got == 0)
            return IoResult { IoStatus::Closed, 0, 0 };
        if (errno == EINTR)
            continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return IoResult { IoStatus::WouldBlock, 0, 0 };
        return IoResult { IoStatus::Failed, 0, errno };
    }
}

IoResult TcpSocket::write(const void* data, usize length)
{
    int descriptor = nativeSocket(m_handle);
    while (true) {
        ssize_t sent = ::send(descriptor, data, length, kSendFlags);
        if (sent >= 0)
            return IoResult { IoStatus::Done, static_cast<usize>(sent), 0 };
        if (errno == EINTR)
            continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return IoResult { IoStatus::WouldBlock, 0, 0 };
        if (errno == EPIPE || errno == ECONNRESET)
            return IoResult { IoStatus::Closed, 0, errno };
        return IoResult { IoStatus::Failed, 0, errno };
    }
}

void TcpSocket::close()
{
    if (m_handle != kInvalidSocketHandle) {
        closeDescriptor(nativeSocket(m_handle));
        m_handle = kInvalidSocketHandle;
    }
}

}
