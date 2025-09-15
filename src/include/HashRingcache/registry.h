#ifndef REGISTRY_H_
#define REGISTRY_H_

#include <atomic>
#include <etcd/Client.hpp>
#include <memory>
#include <thread>

namespace HashRingcache {

class EtcdRegistry {
public:
    EtcdRegistry(const std::string& endpoints = "http://127.0.0.1:2379") {
        etcd_client_ = std::make_unique<etcd::Client>(endpoints);
    }
    ~EtcdRegistry() = default;

    // 將服務名稱和位址寫入 etcd，格式為 /services/{svc_name}/{addr}，並繫結一個租約（lease）。
    // 這樣其他服務可以透過 etcd 查詢到所有可用節點。
    bool Register(const std::string& svc_name, std::string addr);

    // 撤銷租約並刪除服務資訊，確保節點離線時不會被其他服務繼續發現。
    void Unregister();

private:
    auto GetLocalIP() -> std::string;

    void KeepAliveLoop();

    int64_t lease_id_{0};
    std::unique_ptr<etcd::Client> etcd_client_;
    std::string key_;
    std::thread keepalive_thread_;
    std::atomic<bool> is_stop_{false};
};

}  // namespace HashRingcache

#endif
