#ifndef CACHE_H_
#define CACHE_H_

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "HashRingcache/cache.h"
#include "HashRingcache/peer.h"
#include "HashRingcache/singleflight.h"

namespace HashRingcache {

using DataGetter = std::function<ByteViewOptional(const std::string& key)>;

struct GroupStatus {
    std::atomic_int64_t loads;          // 載入次數
    std::atomic_int64_t local_hits;     // 本地快取命中次數
    std::atomic_int64_t local_misses;   // 本地快取未命中次數
    std::atomic_int64_t peer_hits;      // 從對等節點取得成功次數
    std::atomic_int64_t peer_misses;    // 從對等節點取得失敗次數
    std::atomic_int64_t loader_hits;    // 從載入器取得成功次數
    std::atomic_int64_t loader_errors;  // 從載入器取得失敗次數
    std::atomic_int64_t load_duration;  // 載入總耗時（奈秒）
};

enum class SyncFlag {
    SET,
    DELETE,
    INVALIDATE,  // 快取失效，只刪除本地快取，不透過 getter 重新載入
};

class CacheGroup {
public:
    CacheGroup() = default;

    CacheGroup(std::string name, int64_t bytes, DataGetter getter)
        : cache_(std::make_unique<LRUCache>(bytes)), name_(name), getter_(getter) {}

    CacheGroup(const CacheGroup&) = delete;

    auto operator=(const CacheGroup& other) -> CacheGroup& = delete;

    CacheGroup(CacheGroup&& other) {
        cache_ = std::move(other.cache_);
        name_ = std::move(other.name_);
        getter_ = std::move(other.getter_);
    }

    auto operator=(CacheGroup&& other) -> CacheGroup& {
        cache_ = std::move(other.cache_);
        name_ = std::move(other.name_);
        getter_ = std::move(other.getter_);
        return *this;
    }

    auto Get(const std::string& key) -> ByteViewOptional;

    bool Set(const std::string& key, ByteView b, bool is_from_peer = false);

    bool Delete(const std::string& key, bool is_from_peer = false);

    // 處理來自其他節點的失效請求
    bool InvalidateFromPeer(const std::string& key);

    // 自身主動處理失效快取
    bool Invalidate(const std::string& key);

    void SyncToPeers(const std::string& key, SyncFlag op, ByteView value);

    void RegisterPeerPicker(std::unique_ptr<PeerPicker>&& peer_picker);

private:
    auto Load(const std::string& key) -> ByteViewOptional;
    auto LoadData(const std::string& key) -> ByteViewOptional;
    auto LoadFromPeer(Peer* peer, const std::string& key) -> ByteViewOptional;

private:
    std::unique_ptr<LRUCache> cache_;
    std::unique_ptr<PeerPicker> peer_picker_;
    std::string name_;
    std::atomic<bool> is_close_{false};
    DataGetter getter_;
    SingleFlight loader_;
    GroupStatus status_;
};

auto MakeCacheGroup(const std::string& name, int64_t bytes, DataGetter getter) -> CacheGroup&;
auto GetCacheGroup(const std::string& name) -> CacheGroup*;

}  // namespace HashRingcache

#endif /* CACHE_H_ */
