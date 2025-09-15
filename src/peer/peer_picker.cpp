#include "HashRingcache/peer.h"

#include <cassert>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include <fmt/core.h>
#include <spdlog/spdlog.h>
#include <etcd/Client.hpp>
#include <etcd/Response.hpp>
#include <etcd/Value.hpp>
#include <etcd/Watcher.hpp>

#include "HashRingcache/consistent_hash.h"

namespace HashRingcache {

PeerPicker::PeerPicker(const std::string& addr, const std::string& svc_name, const std::string& etcd_endpoints,
                       HashConfig cfg)
    : self_addr_(addr), service_name_(svc_name), cons_hash_(cfg) {
    etcd_client_ = std::make_shared<etcd::Client>(etcd_endpoints);

    // 啟動服務發現
    if (!StartServiceDiscovery()) {
        spdlog::error("Failed to start service discovery.");
        throw std::runtime_error("Failed to start service discovery.");
    }
}

PeerPicker::~PeerPicker() {
    etcd_watcher_->Cancel();
    if (etcd_watch_thread_.joinable()) {
        etcd_watch_thread_.join();
    }
}

bool PeerPicker::StartServiceDiscovery() {
    // 取得所有可用的節點
    if (!FetchAllServices()) {
        return false;
    }
    etcd_watch_thread_ = std::thread{[this] { this->WatchServiceChanges(); }};
    return true;
}

void PeerPicker::WatchServiceChanges() {
    std::string prefix_key = "/services/" + service_name_ + "/";
    spdlog::debug("Starting etcd watcher for prefix: {}", prefix_key);
    etcd_watcher_ = std::make_unique<etcd::Watcher>(
        *etcd_client_, prefix_key, [this](etcd::Response resp) { HandleWatchEvents(resp); }, true);
    etcd_watcher_->Wait();
}

void PeerPicker::HandleWatchEvents(const etcd::Response& resp) {
    std::lock_guard lock{mtx_};
    if (!resp.is_ok()) {
        spdlog::error("Failed to watching etcd: {}", resp.error_message());
        return;
    }
    for (const auto& event : resp.events()) {
        std::string key = event.kv().key();
        std::string addr = ParseAddrFromKey(key);
        if (addr.empty() || addr == self_addr_) {
            continue;
        }
        switch (event.event_type()) {
            case etcd::Event::EventType::PUT: {
                Set(addr);
                spdlog::debug("Service added: {} (key: {})", addr, key);
                break;
            }
            case etcd::Event::EventType::DELETE_: {
                Remove(addr);
                spdlog::debug("Service removed: {} (key: {})", addr, key);
                break;
            }
            default:
                spdlog::debug("Unknown event type: {} for key: {}", static_cast<int>(event.event_type()), key);
                break;
        }
    }
}

auto PeerPicker::PickPeer(const std::string& key) -> Peer* {
    std::lock_guard lock{mtx_};
    auto peer_name = cons_hash_.Get(key);
    if (!peer_name.empty() && peer_name != self_addr_) {
        spdlog::debug("PickPeer get key [{}] from node [{}]", key, peer_name);
        return peers_[peer_name].get();
    }
    return nullptr;
}

auto PeerPicker::GetAllPeers() -> std::vector<Peer*> {
    std::lock_guard lock{mtx_};
    std::vector<Peer*> all_peers;
    for (const auto& [addr, peer] : peers_) {
        if (addr != self_addr_) {  // 排除自己
            all_peers.push_back(peer.get());
        }
    }
    return all_peers;
}

bool PeerPicker::FetchAllServices() {
    std::string prefix_key = "/services/" + service_name_ + "/";
    etcd::Response resp = etcd_client_->ls(prefix_key).get();  // 列出指定前綴下的所有鍵

    if (!resp.is_ok()) {
        spdlog::error("Failed to get all services from etcd now: {}", resp.error_message());
        return false;
    }

    // 每個 PeerPicker 都維護一個一致性雜湊環
    // 節點資訊透過 etcd 同步：每個節點將自己的位址註冊到 etcd，其他節點透過監聽 etcd 來發現新節點或節點離線
    // 雜湊環本地更新：當發現節點變化時，每個 PeerPicker 會在本地更新自己的一致性雜湊環
    std::unique_lock lock{mtx_};
    for (const auto& key : resp.keys()) {
        std::string addr = ParseAddrFromKey(key);
        if (!addr.empty() && addr != self_addr_) {
            Set(addr);
            spdlog::debug("Discovered service at {}", addr);
        }
    }
    return true;
}

void PeerPicker::Set(const std::string& addr) {
    auto peer = std::make_shared<Peer>(addr);
    cons_hash_.Add({addr});
    peers_[addr] = peer;
}

void PeerPicker::Remove(const std::string& addr) {
    cons_hash_.Remove(addr);
    peers_.erase(addr);
}

auto PeerPicker::ParseAddrFromKey(const std::string& key) -> std::string {
    std::string prefix = "/services/" + service_name_ + "/";
    if (key.rfind(prefix, 0) == 0) {  // 檢查是否以 prefix 開頭
        return key.substr(prefix.length());
    }
    return "";
}

}  // namespace HashRingcache
