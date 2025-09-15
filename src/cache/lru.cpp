#include "HashRingcache/cache.h"

#include <mutex>
#include <optional>

namespace HashRingcache {

auto LRUCache::Get(const std::string& key) -> ByteViewOptional {
    std::lock_guard lock{mtx_};
    if (cache_.find(key) == cache_.end()) {
        return std::nullopt;
    }
    auto ele = cache_[key];
    auto [k, value] = *ele;
    list_.erase(ele);
    list_.emplace_front(key, value);
    cache_[key] = list_.begin();
    return value;
}

void LRUCache::Set(const std::string& key, const ByteView& value) {
    std::lock_guard lock{mtx_};
    if (cache_.find(key) != cache_.end()) {
        // 移除舊的
        auto ele = cache_[key];
        bytes_ += value.Len() - ele->value_.Len();
        list_.erase(ele);
    } else {
        bytes_ += key.size() + value.Len();
    }
    // 插入新的
    list_.emplace_front(key, value);
    cache_[key] = list_.begin();

    // 當 LRUCache 中還有快取時，如果此時 LRUCache 中的容量超過規定大小，就持續將最久未使用的快取淘汰
    while (max_bytes_ != 0 && bytes_ > max_bytes_ && !list_.empty()) {
        RemoveOldest();
    }
}

void LRUCache::Delete(const std::string& key) {
    std::lock_guard lock{mtx_};
    if (cache_.find(key) == cache_.end()) {
        return;
    }
    auto elem_iter = cache_[key];
    auto [_, value] = *elem_iter;
    list_.erase(elem_iter);
    cache_.erase(key);
    bytes_ -= key.size() + value.Len();
    if (evicted_func_) {
        evicted_func_(key, value);
    }
}

void LRUCache::RemoveOldest() {
    if (list_.empty()) {
        return;
    }
    auto [key, value] = list_.back();
    cache_.erase(key);
    list_.pop_back();
    bytes_ -= key.size() + value.Len();
    if (evicted_func_) {
        evicted_func_(key, value);
    }
}

}  // namespace HashRingcache
