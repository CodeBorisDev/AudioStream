#pragma once

#include <atomic>
#include <cstdint>
#include <cstddef>

namespace audiostream::network {

class NetworkStatistics {
public:
    NetworkStatistics() = default;
    ~NetworkStatistics() = default;

    void Reset();

    // Incrementers & Setters
    void IncrementPacketsSent(uint64_t count = 1);
    void IncrementBytesSent(uint64_t bytes);
    void IncrementDroppedPackets(uint64_t count = 1);
    void SetConnectedClients(size_t count);
    void UpdateRates(double elapsedSecs);

    // Getters
    uint64_t GetPacketsSent() const;
    uint64_t GetBytesSent() const;
    uint64_t GetDroppedPackets() const;
    size_t   GetConnectedClients() const;
    double   GetBitrateKbps() const;
    double   GetPacketRatePps() const;

private:
    std::atomic<uint64_t> packets_sent_{0};
    std::atomic<uint64_t> bytes_sent_{0};
    std::atomic<uint64_t> dropped_packets_{0};
    std::atomic<size_t>   connected_clients_{0};

    std::atomic<double>   bitrate_kbps_{0.0};
    std::atomic<double>   packet_rate_pps_{0.0};

    uint64_t last_bytes_{0};
    uint64_t last_packets_{0};
};

} // namespace audiostream::network
