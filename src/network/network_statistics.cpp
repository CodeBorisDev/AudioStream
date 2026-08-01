#include "network/network_statistics.h"

namespace audiostream::network {

void NetworkStatistics::Reset() {
    packets_sent_.store(0, std::memory_order_relaxed);
    bytes_sent_.store(0, std::memory_order_relaxed);
    dropped_packets_.store(0, std::memory_order_relaxed);
    connected_clients_.store(0, std::memory_order_relaxed);
    bitrate_kbps_.store(0.0, std::memory_order_relaxed);
    packet_rate_pps_.store(0.0, std::memory_order_relaxed);
    last_bytes_ = 0;
    last_packets_ = 0;
}

void NetworkStatistics::IncrementPacketsSent(uint64_t count) {
    packets_sent_.fetch_add(count, std::memory_order_relaxed);
}

void NetworkStatistics::IncrementBytesSent(uint64_t bytes) {
    bytes_sent_.fetch_add(bytes, std::memory_order_relaxed);
}

void NetworkStatistics::IncrementDroppedPackets(uint64_t count) {
    dropped_packets_.fetch_add(count, std::memory_order_relaxed);
}

void NetworkStatistics::SetConnectedClients(size_t count) {
    connected_clients_.store(count, std::memory_order_relaxed);
}

void NetworkStatistics::UpdateRates(double elapsedSecs) {
    if (elapsedSecs <= 0.0) return;

    uint64_t currentBytes   = GetBytesSent();
    uint64_t currentPackets = GetPacketsSent();

    uint64_t diffBytes   = (currentBytes >= last_bytes_) ? (currentBytes - last_bytes_) : 0;
    uint64_t diffPackets = (currentPackets >= last_packets_) ? (currentPackets - last_packets_) : 0;

    last_bytes_   = currentBytes;
    last_packets_ = currentPackets;

    double kbps = (static_cast<double>(diffBytes) * 8.0 / 1000.0) / elapsedSecs;
    double pps  = static_cast<double>(diffPackets) / elapsedSecs;

    bitrate_kbps_.store(kbps, std::memory_order_relaxed);
    packet_rate_pps_.store(pps, std::memory_order_relaxed);
}

uint64_t NetworkStatistics::GetPacketsSent() const {
    return packets_sent_.load(std::memory_order_relaxed);
}

uint64_t NetworkStatistics::GetBytesSent() const {
    return bytes_sent_.load(std::memory_order_relaxed);
}

uint64_t NetworkStatistics::GetDroppedPackets() const {
    return dropped_packets_.load(std::memory_order_relaxed);
}

size_t NetworkStatistics::GetConnectedClients() const {
    return connected_clients_.load(std::memory_order_relaxed);
}

double NetworkStatistics::GetBitrateKbps() const {
    return bitrate_kbps_.load(std::memory_order_relaxed);
}

double NetworkStatistics::GetPacketRatePps() const {
    return packet_rate_pps_.load(std::memory_order_relaxed);
}

} // namespace audiostream::network
