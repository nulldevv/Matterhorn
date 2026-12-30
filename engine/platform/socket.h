#pragma once

#include "base/compiler.h"

namespace mh::platform {

enum class AddressFamily : u8 {
    Unspecified,
    IPv4,
    IPv6,
};

class SocketAddress {
public:
    SocketAddress() = default;

    static bool fromIPv4(const u8* address, u16 port, SocketAddress& result);
    static bool fromIPv6(const u8* address, u16 port, u32 scope, SocketAddress& result);

    AddressFamily addressFamily() const { return m_family; }
    bool isIpv6() const { return m_family == AddressFamily::IPv6; }
    const u8* addressBytes() const { return m_address; }
    u32 scope() const { return m_scope; }
    u16 port() const { return m_port; }
    void setPort(u16 port) { m_port = port; }
    usize format(char* output, usize capacity) const;

private:
    AddressFamily m_family { AddressFamily::Unspecified };
    u8 m_address[16] {};
    u16 m_port { 0 };
    u32 m_scope { 0 };
};

enum class IoStatus : u8 {
    Done,
    WouldBlock,
    Closed,
    Failed,
};

struct IoResult {
    IoStatus status;
    usize bytes;
    int error;
};

using SocketHandle = uptr;
inline constexpr SocketHandle kInvalidSocketHandle = ~static_cast<SocketHandle>(0);

class TcpSocket {
public:
    TcpSocket() = default;
    ~TcpSocket();

    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    TcpSocket(TcpSocket&& other) noexcept
        : m_handle(other.m_handle)
    {
        other.m_handle = kInvalidSocketHandle;
    }

    TcpSocket& operator=(TcpSocket&& other) noexcept;

    int beginConnect(const SocketAddress& address);
    int finishConnect();

    IoResult read(void* buffer, usize capacity);
    IoResult write(const void* data, usize length);

    void close();
    bool isOpen() const { return m_handle != kInvalidSocketHandle; }
    SocketHandle descriptor() const { return m_handle; }

private:
    SocketHandle m_handle { kInvalidSocketHandle };
};

bool setNonBlocking(SocketHandle handle);

}
