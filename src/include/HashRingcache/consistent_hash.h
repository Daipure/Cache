#ifndef CONSISTENT_HASH_H_
#define CONSISTENT_HASH_H_

#include <atomic>
#include <cstdint>
#include <functional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <fmt/core.h>

namespace HashRingcache {

// CRC32 IEEE 雜湊函數，相容 Go 的 crc32.ChecksumIEEE
uint32_t Crc32IEEE(const std::string& data);

// 一致性雜湊配置
struct HashConfig {
    // 每個真實節點對應的虛擬節點數
    int replicas;
    // 最小虛擬節點數
    int min_replicas;
    // 最大虛擬節點數
    int max_replicas;
    // 雜湊函數
    std::function<uint32_t(const std::string&)> hash_func;
    // 負載均衡閾值，超過此值觸發虛擬節點調整
    double load_balance_threshold;
};

// DefaultConfig 預設配置
const HashConfig kDefaultConfig = {
    50,   10, 200, Crc32IEEE,
    0.25,  // 25% 的負載不均衡度觸發調整
};

// Map 一致性雜湊實作
class ConsistentHashMap {
public:
    // New 建立一致性雜湊實例
    explicit ConsistentHashMap(HashConfig cfg = kDefaultConfig);

    // 解構函數，確保負載均衡器執行緒正確停止
    ~ConsistentHashMap();

    // Add 新增節點
    // 返回 true 表示成功，false 表示失敗
    bool Add(const std::vector<std::string>& nodes);

    // Remove 移除節點
    // 返回 true 表示成功，false 表示失敗
    bool Remove(const std::string& node);

    // Get 取得節點
    auto Get(const std::string& key) -> std::string;

    // GetStats 取得負載統計資訊
    auto GetStats() -> std::unordered_map<std::string, double>;

private:
    // addNode 新增節點的虛擬節點
    void AddNode(const std::string& node, int replicas);

    // checkAndRebalance 檢查並重新平衡虛擬節點
    void CheckAndRebalance();

    // rebalanceNodes 重新平衡節點
    void RebalanceNodes();

    // startBalancer 啟動負載均衡器執行緒
    void StartBalancer();

private:
    mutable std::shared_mutex mtx_;  // 讀寫互斥量，類似於 Go 的 sync.RWMutex
    // 配置資訊
    HashConfig config_;

    // 雜湊環
    std::vector<int> keys_;
    // 雜湊環到節點的對映
    std::unordered_map<int, std::string> hash_map_;
    // 節點到虛擬節點數量的對映
    std::unordered_map<std::string, int> node_replicas_;
    // 節點負載統計
    // 使用 std::atomic<long long> 保證對 nodeCounts 中每個節點計數的原子操作
    std::unordered_map<std::string, std::atomic<long long>> node_counts_;
    // 總請求數
    std::atomic<long long> total_requests_;

    std::thread balancer_thread_;         // 負載均衡器執行緒
    std::atomic<bool> is_balancer_stop_;  // 控制負載均衡器執行緒停止的旗標
};

}  // namespace HashRingcache

#endif /* CONSISTENT_HASH_H_ */
