#ifndef GRPC_SERVER_H_
#define GRPC_SERVER_H_

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include <grpcpp/grpcpp.h>
#include <etcd/Client.hpp>

#include "HashRingcache.grpc.pb.h"
#include "HashRingcache.pb.h"
#include "HashRingcache/registry.h"

namespace HashRingcache {

struct ServerOptions {
    std::vector<std::string> etcd_endpoints;
    std::chrono::milliseconds dial_timeout;
    int max_msg_size;  // 位元組
    bool tls;
    std::string cert_file;
    std::string key_file;

    // 預設建構函式以設定預設值
    ServerOptions()
        : etcd_endpoints({"http://127.0.0.1:2379"}),
          dial_timeout(std::chrono::seconds(5)),
          max_msg_size(4 << 20),  // 4MB
          tls(false) {}
};

// 選項的函式類型
using ServerOption = std::function<void(ServerOptions*)>;

// 選項函式
inline auto WithEtcdEndpoints(const std::vector<std::string>& endpoints) -> ServerOption {
    return [endpoints](ServerOptions* o) { o->etcd_endpoints = endpoints; };
}

inline auto WithDialTimeout(std::chrono::milliseconds timeout) -> ServerOption {
    return [timeout](ServerOptions* o) { o->dial_timeout = timeout; };
}

inline auto WithTLS(const std::string& certFile, const std::string& keyFile) -> ServerOption {
    return [certFile, keyFile](ServerOptions* o) {
        o->tls = true;
        o->cert_file = certFile;
        o->key_file = keyFile;
    };
}

class CacheGrpcServer final : public pb::HashRingcacheService::Service {
public:
    CacheGrpcServer(const std::string& addr, const std::string& svc_name, ServerOptions opts = ServerOptions{});
    ~CacheGrpcServer() = default;

    auto Get(grpc::ServerContext* context, const pb::Request* request, pb::GetResponse* response)
        -> grpc::Status override;

    auto Set(::grpc::ServerContext* context, const pb::Request* request, pb::SetResponse* response)
        -> grpc::Status override;

    auto Delete(grpc::ServerContext* context, const pb::Request* request, pb::DeleteResponse* response)
        -> grpc::Status override;

    auto Invalidate(grpc::ServerContext* context, const pb::Request* request, pb::InvalidateResponse* response)
        -> grpc::Status override;

    void Start();

    void Stop();

private:
    // 用於載入 TLS 憑證的輔助程式
    auto LoadTLSCredentials(const std::string& cert_file, const std::string& key_file)
        -> std::shared_ptr<grpc::ServerCredentials>;

private:
    std::string addr_;
    std::string svc_name_;

    std::unique_ptr<grpc::Server> grpc_server_;
    std::unique_ptr<EtcdRegistry> etcd_register_;

    std::atomic<bool> is_stop_;

    ServerOptions opts_;
};

}  // namespace HashRingcache

#endif
