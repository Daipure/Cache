// 透過執行緒安全的快取機制，確保對同一個鍵（key）的多次並行請求只會執行一次實際操作，其他請求會等待並重複使用結果

#ifndef SINGLEFLIGHT_H_
#define SINGLEFLIGHT_H_

#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "HashRingcache/cache.h"

namespace HashRingcache {

class SingleFlight {
    using Result = std::optional<ByteView>;
    using Func = std::function<Result()>;

public:
    Result Do(const std::string& key, Func func) {
        std::unique_lock<std::mutex> glock(mtx_);

        // 檢查是否有進行中的呼叫
        if (map_.find(key) != map_.end()) {
            auto existing_call = map_[key];
            glock.unlock();  // 釋放群組鎖，避免阻塞其他鍵的處理

            // 直接等待 future 的結果
            auto result = existing_call->fut.get();
            return result;
        }

        // 建立新的呼叫物件
        auto new_call = std::make_shared<Call>();
        map_[key] = new_call;
        glock.unlock();

        // 執行使用者函式並設定 promise
        Result val = func();
        new_call->prom.set_value(val);

        // 確保從對映中刪除條目
        std::lock_guard<std::mutex> lock(mtx_);
        map_.erase(key);

        return val;
    }

private:
    struct Call {
        std::promise<Result> prom;
        std::shared_future<Result> fut = prom.get_future().share();
    };

    std::mutex mtx_;
    std::unordered_map<std::string, std::shared_ptr<Call>> map_;
};

}  // namespace HashRingcache

#endif /* SINGLEFLIGHT_H_ */
