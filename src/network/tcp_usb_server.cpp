#include "network/tcp_usb_server.h"
#include "network/protocol/packet_deserializer.h"
#include "network/protocol/packet_serializer.h"
#include <algorithm>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#define INVALID_SOCKET (~0ULL)
#define SOCKET_ERROR (-1)
typedef int SOCKET;
#endif

namespace audiostream::network {

TcpUsbServer::TcpUsbServer(std::shared_ptr<logger::Logger> logger,
                           std::shared_ptr<NetworkStatistics> stats)
    : logger_(std::move(logger)), stats_(std::move(stats)) {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0) {
        wsa_initialized_ = true;
    }
#endif
}

TcpUsbServer::~TcpUsbServer() {
    Close();
#ifdef _WIN32
    if (wsa_initialized_) {
        WSACleanup();
        wsa_initialized_ = false;
    }
#endif
}

bool TcpUsbServer::Initialize(uint16_t port, const std::string& serverName, const std::string& bindAddress) {
    Close();
    if (!serverName.empty()) {
        server_name_ = serverName;
    }

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        if (logger_) logger_->Error("[TcpUsbServer] Failed to create TCP listener socket.");
        return false;
    }

    listen_socket_ = static_cast<uint64_t>(s);

    int reuse = 1;
    setsockopt(static_cast<SOCKET>(listen_socket_), SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    if (bindAddress.empty() || bindAddress == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, bindAddress.c_str(), &addr.sin_addr);
    }

    if (bind(static_cast<SOCKET>(listen_socket_), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        if (logger_) logger_->Error("[TcpUsbServer] Failed to bind TCP port " + std::to_string(port));
        Close();
        return false;
    }

    if (listen(static_cast<SOCKET>(listen_socket_), 8) != 0) {
        if (logger_) logger_->Error("[TcpUsbServer] Failed to listen on TCP port " + std::to_string(port));
        Close();
        return false;
    }

#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket(static_cast<SOCKET>(listen_socket_), FIONBIO, &nonBlocking);
#else
    int flags = fcntl(static_cast<int>(listen_socket_), F_GETFL, 0);
    if (flags != -1) fcntl(static_cast<int>(listen_socket_), F_SETFL, flags | O_NONBLOCK);
#endif

    bound_port_ = port;
    is_open_    = true;
    if (logger_) {
        logger_->Info("[TcpUsbServer] USB Direct TCP listener started on " + bindAddress + ":" + std::to_string(port));
    }
    return true;
}

void TcpUsbServer::Close() {
    {
        std::lock_guard<std::mutex> lock(clients_mutex_);
        for (auto& c : clients_) {
            if (c.socket_handle != ~0ULL) {
#ifdef _WIN32
                closesocket(static_cast<SOCKET>(c.socket_handle));
#else
                close(static_cast<int>(c.socket_handle));
#endif
            }
        }
        clients_.clear();
    }

    if (listen_socket_ != ~0ULL) {
#ifdef _WIN32
        closesocket(static_cast<SOCKET>(listen_socket_));
#else
        close(static_cast<int>(listen_socket_));
#endif
        listen_socket_ = ~0ULL;
    }
    is_open_ = false;
}

void TcpUsbServer::SetServerName(const std::string& name) {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    if (!name.empty()) server_name_ = name;
}

size_t TcpUsbServer::GetClientCount() const {
    std::lock_guard<std::mutex> lock(clients_mutex_);
    return clients_.size();
}

void TcpUsbServer::AcceptPendingClients() {
    if (!is_open_ || listen_socket_ == ~0ULL) return;

    for (;;) {
        sockaddr_in clientAddr{};
#ifdef _WIN32
        int addrLen = sizeof(clientAddr);
#else
        socklen_t addrLen = sizeof(clientAddr);
#endif
        SOCKET cs = accept(static_cast<SOCKET>(listen_socket_),
                           reinterpret_cast<sockaddr*>(&clientAddr), &addrLen);
        if (cs == INVALID_SOCKET) {
            break;
        }

        // Disable Nagle's algorithm and set non-blocking + 256 KB send buffer
        int noDelay = 1;
        setsockopt(cs, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));

        int sndBuf = 262144;
        setsockopt(cs, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&sndBuf), sizeof(sndBuf));

#ifdef _WIN32
        u_long nonBlocking = 1;
        ioctlsocket(cs, FIONBIO, &nonBlocking);
#else
        int flags = fcntl(cs, F_GETFL, 0);
        if (flags != -1) fcntl(cs, F_SETFL, flags | O_NONBLOCK);
#endif

        char ipBuf[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &clientAddr.sin_addr, ipBuf, sizeof(ipBuf));

        TcpUsbClient client;
        client.socket_handle = static_cast<uint64_t>(cs);
        client.ip            = ipBuf;
        client.port          = ntohs(clientAddr.sin_port);
        client.session_id    = next_session_id_++;
        client.handshaked    = true; // Immediately streamable over USB TCP; Hello refines metadata & returns ServerInfo

        {
            std::lock_guard<std::mutex> lock(clients_mutex_);
            clients_.push_back(std::move(client));
        }

        if (logger_) {
            logger_->Info("[TcpUsbServer] USB/TCP client connected: " + std::string(ipBuf) + ":" +
                          std::to_string(ntohs(clientAddr.sin_port)));
        }
    }
}

bool TcpUsbServer::SendAll(uint64_t sockHandle, const uint8_t* data, size_t size) {
    if (sockHandle == ~0ULL || !data || size == 0) return false;
    size_t sentTotal = 0;
    int retries = 0;
    while (sentTotal < size) {
        int sent = send(static_cast<SOCKET>(sockHandle),
                        reinterpret_cast<const char*>(data + sentTotal),
                        static_cast<int>(size - sentTotal),
                        0);
        if (sent > 0) {
            sentTotal += static_cast<size_t>(sent);
            continue;
        }
#ifdef _WIN32
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK && retries < 3) {
            ++retries;
            Sleep(1);
            continue;
        }
#endif
        return false;
    }
    return true;
}

void TcpUsbServer::ProcessClientBuffer(TcpUsbClient& client, bool& shouldRemove) {
    shouldRemove = false;

    while (client.rx_buffer.size() >= protocol::PacketSerializer::HEADER_WIRE_SIZE) {
        const uint8_t* buf = client.rx_buffer.data();
        uint16_t magic = (static_cast<uint16_t>(buf[0]) << 8) | static_cast<uint16_t>(buf[1]);
        if (magic != protocol::STREAM_MAGIC) {
            // Re-sync or drop corrupted stream
            client.rx_buffer.erase(client.rx_buffer.begin());
            continue;
        }

        uint16_t payloadSize = (static_cast<uint16_t>(buf[21]) << 8) | static_cast<uint16_t>(buf[22]);
        size_t totalPacketSize = protocol::PacketSerializer::HEADER_WIRE_SIZE + payloadSize;
        if (client.rx_buffer.size() < totalPacketSize) {
            break; // Wait for remaining bytes
        }

        protocol::PacketHeader hdr;
        std::vector<uint8_t> payload;
        if (protocol::PacketDeserializer::Deserialize(client.rx_buffer.data(), totalPacketSize, hdr, payload)) {
            if (hdr.type == protocol::PacketType::DiscoverServer || hdr.type == protocol::PacketType::Hello) {
                if (hdr.type == protocol::PacketType::Hello) {
                    if (hdr.session_id > 0) client.session_id = hdr.session_id;
                    if (!payload.empty()) {
                        client.device_name.assign(payload.begin(), payload.end());
                    }
                    client.handshaked = true;
                    if (logger_) {
                        logger_->Info("[TcpUsbServer] USB client handshake: " + client.device_name +
                                      " (" + client.ip + ":" + std::to_string(client.port) + ")");
                    }
                }

                protocol::PacketHeader respHdr;
                respHdr.magic        = protocol::STREAM_MAGIC;
                respHdr.version      = protocol::STREAM_VERSION;
                respHdr.type         = protocol::PacketType::ServerInfo;
                respHdr.session_id   = client.session_id;
                respHdr.sequence     = 0;
                respHdr.timestamp    = hdr.timestamp;

                std::vector<uint8_t> namePayload(server_name_.begin(), server_name_.end());
                respHdr.payload_size = static_cast<uint16_t>(namePayload.size());
                auto wireResp = protocol::PacketSerializer::Serialize(respHdr, namePayload);
                SendAll(client.socket_handle, wireResp.data(), wireResp.size());
            } else if (hdr.type == protocol::PacketType::Disconnect) {
                shouldRemove = true;
                return;
            }
        }

        client.rx_buffer.erase(client.rx_buffer.begin(), client.rx_buffer.begin() + totalPacketSize);
    }
}

bool TcpUsbServer::Poll() {
    if (!is_open_) return false;
    AcceptPendingClients();

    bool hadActivity = false;
    uint8_t tmp[4096];

    std::lock_guard<std::mutex> lock(clients_mutex_);
    for (auto it = clients_.begin(); it != clients_.end();) {
        bool removeClient = false;
        for (;;) {
            int r = recv(static_cast<SOCKET>(it->socket_handle),
                         reinterpret_cast<char*>(tmp), sizeof(tmp), 0);
            if (r > 0) {
                hadActivity = true;
                it->rx_buffer.insert(it->rx_buffer.end(), tmp, tmp + r);
                ProcessClientBuffer(*it, removeClient);
                if (removeClient) break;
            } else if (r == 0) {
                removeClient = true; // Clean TCP close by phone
                break;
            } else {
#ifdef _WIN32
                int err = WSAGetLastError();
                if (err != WSAEWOULDBLOCK) {
                    removeClient = true;
                }
#endif
                break;
            }
        }

        if (removeClient) {
            if (logger_) {
                logger_->Info("[TcpUsbServer] USB/TCP client disconnected: " + it->ip + ":" + std::to_string(it->port));
            }
#ifdef _WIN32
            closesocket(static_cast<SOCKET>(it->socket_handle));
#else
            close(static_cast<int>(it->socket_handle));
#endif
            it = clients_.erase(it);
        } else {
            ++it;
        }
    }

    return hadActivity;
}

size_t TcpUsbServer::BroadcastAudioPacket(const std::vector<uint8_t>& wireData) {
    if (!is_open_ || wireData.size() < protocol::PacketSerializer::HEADER_WIRE_SIZE) return 0;

    std::vector<uint8_t> packetBuf = wireData;
    size_t sentCount = 0;

    std::lock_guard<std::mutex> lock(clients_mutex_);
    for (auto it = clients_.begin(); it != clients_.end();) {
        if (!it->handshaked) {
            ++it;
            continue;
        }

        // Patch target session_id (Big Endian, bytes 5..8 of 23-byte header)
        uint32_t sid = it->session_id;
        packetBuf[5] = static_cast<uint8_t>((sid >> 24) & 0xFF);
        packetBuf[6] = static_cast<uint8_t>((sid >> 16) & 0xFF);
        packetBuf[7] = static_cast<uint8_t>((sid >> 8) & 0xFF);
        packetBuf[8] = static_cast<uint8_t>(sid & 0xFF);

        if (SendAll(it->socket_handle, packetBuf.data(), packetBuf.size())) {
            ++sentCount;
            if (stats_) {
                stats_->IncrementPacketsSent();
                stats_->IncrementBytesSent(packetBuf.size());
            }
            ++it;
        } else {
            if (logger_) {
                logger_->Warn("[TcpUsbServer] Send failed, dropping USB/TCP client: " + it->ip + ":" + std::to_string(it->port));
            }
            if (stats_) stats_->IncrementDroppedPackets();
#ifdef _WIN32
            closesocket(static_cast<SOCKET>(it->socket_handle));
#else
            close(static_cast<int>(it->socket_handle));
#endif
            it = clients_.erase(it);
        }
    }

    return sentCount;
}

} // namespace audiostream::network
