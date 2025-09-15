#ifndef HTTP_H_
#define HTTP_H_

#include <fmt/core.h>
#include <grpcpp/channel.h>
#include <grpcpp/grpcpp.h>

#include <etcd/Client.hpp>
#include <etcd/Response.hpp>
#include <memory>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "HashRingcache.grpc.pb.h"
#include "HashRingcache/cache.h"
#include "HashRingcache/consistent_hash.h"

namespace HashRingcache {

/**
 * @brief 代表一個服務節點
 *
 */
class Peer {
public:
    explicit Peer(const std::string& addr);

    auto Get(const std::string& group_name, const std::string& key) -> ByteViewOptional;
    bool Set(const std::string& group_name, const std::string& key, ByteView data);
    bool Delete(const std::string& group_name, const std::string& key);
    bool Invalidate(const std::string& group_name, const std::string& key);

private:
    std::string addr_;  // addr = ip:port，且 addr 將作為這個節點在一致性雜湊環中的 name
    std::shared_ptr<grpc::Channel> channel_;
    std::unique_ptr<pb::HashRingcacheService::Stub> grpc_client_;
};

class PeerPicker {
public:
    PeerPicker(const std::string& addr, const std::string& service_name, const std::string& etcd_endpoints,
               HashConfig cfg = kDefaultConfig);
    ~PeerPicker();

    // 選擇一個 Peer 節點
    auto PickPeer(const std::string& key) -> Peer*;

    // 取得所有節點（用於廣播）
    auto GetAllPeers() -> std::vector<Peer*>;

private:
    bool StartServiceDiscovery();
    void WatchServiceChanges();
    void HandleWatchEvents(const etcd::Response& resp);
    bool FetchAllServices();
    void Set(const std::string& addr);
    void Remove(const std::string& addr);
    auto ParseAddrFromKey(const std::string& key) -> std::string;

private:
    std::string self_addr_;
    std::string service_name_;
    std::shared_mutex mtx_;
    std::unordered_map<std::string, std::shared_ptr<Peer>> peers_;  // 節點名稱和節點本身的對映
    std::shared_ptr<etcd::Client> etcd_client_;
    std::unique_ptr<etcd::Watcher> etcd_watcher_;
    std::thread etcd_watch_thread_;
    ConsistentHashMap cons_hash_;  // 一致性雜湊，儲存所有（虛擬）節點的雜湊值
};

}  // namespace HashRingcache

#endif /* HTTP_H_ */
