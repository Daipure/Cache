#include "HashRingcache/grpc_server.h"

#include <fmt/base.h>
#include <grpcpp/health_check_service_interface.h>
#include <grpcpp/security/server_credentials.h>
#include <grpcpp/server_builder.h>
#include <spdlog/spdlog.h>

#include <memory>

#include "HashRingcache.pb.h"
#include "HashRingcache/group.h"

namespace HashRingcache {

CacheGrpcServer::CacheGrpcServer(const std::string& addr, const std::string& svc_name, ServerOptions opts)
    : addr_(addr), svc_name_(svc_name), opts_(opts) {
    // 建立 etcd 註冊器
    etcd_register_ = std::make_unique<EtcdRegistry>(opts_.etcd_endpoints[0]);
    if (!etcd_register_->Register(svc_name_, addr_)) {
        throw std::runtime_error("[HashRingcache] Failed to register service with etcd");
    }
}

auto CacheGrpcServer::Get(grpc::ServerContext* context, const pb::Request* request, pb::GetResponse* response)
    -> grpc::Status {
    auto group = GetCacheGroup(request->group());
    if (!group) {
        return grpc::Status(grpc::StatusCode::NOT_FOUND, "Group not found");
    }
    auto value = group->Get(request->key());
    if (!value) {
        return grpc::Status(grpc::StatusCode::NOT_FOUND, "Key not found");
    }
    response->set_value(value->ToString());
    return grpc::Status::OK;
}

auto CacheGrpcServer::Set(grpc::ServerContext* context, const pb::Request* request, pb::SetResponse* response)
    -> grpc::Status {
    auto group = GetCacheGroup(request->group());
    if (!group) {
        return grpc::Status(grpc::StatusCode::NOT_FOUND, "Group not found");
    }
    bool is_gateway = context->client_metadata().find("is_gateway") != context->client_metadata().end();
    bool is_from_peer = !is_gateway;
    bool is_set = group->Set(request->key(), request->value(), is_from_peer);
    response->set_value(is_set);
    return grpc::Status::OK;
}

auto CacheGrpcServer::Delete(grpc::ServerContext* context, const pb::Request* request, pb::DeleteResponse* response)
    -> grpc::Status {
    auto group = GetCacheGroup(request->group());
    if (!group) {
        return grpc::Status(grpc::StatusCode::NOT_FOUND, "Group not found");
    }
    bool is_gateway = context->client_metadata().find("is_gateway") != context->client_metadata().end();
    bool is_from_peer = !is_gateway;
    bool is_delete = group->Delete(request->key(), is_from_peer);
    response->set_value(is_delete);
    return grpc::Status::OK;
}

auto CacheGrpcServer::Invalidate(grpc::ServerContext* context, const pb::Request* request,
                                 pb::InvalidateResponse* response) -> grpc::Status {
    auto group = GetCacheGroup(request->group());
    if (!group) {
        return grpc::Status(grpc::StatusCode::NOT_FOUND, "Group not found");
    }
    // Invalidate RPC 呼叫總是來自其他節點，呼叫 InvalidateFromPeer 避免循環傳播
    bool is_invalidate = group->InvalidateFromPeer(request->key());
    response->set_value(is_invalidate);
    return grpc::Status::OK;
}

// 啟動 gRPC 伺服器
void CacheGrpcServer::Start() {
    try {
        // 設定 gRPC 伺服器選項
        grpc::ServerBuilder builder;

        // 設定最大訊息大小
        builder.SetMaxReceiveMessageSize(opts_.max_msg_size);
        builder.SetMaxSendMessageSize(opts_.max_msg_size);

        // 設定 TLS 或非安全連線
        if (opts_.tls) {
            auto creds = LoadTLSCredentials(opts_.cert_file, opts_.key_file);
            if (!creds) {
                throw std::runtime_error("Failed to load TLS credentials");
            }
            builder.AddListeningPort(addr_, creds);
        } else {
            builder.AddListeningPort(addr_, grpc::InsecureServerCredentials());
        }

        // 啟用預設健康檢查服務
        grpc::EnableDefaultHealthCheckService(true);
        builder.SetOption(grpc::MakeChannelArgumentOption(GRPC_ARG_KEEPALIVE_TIME_MS, 30000));
        builder.SetOption(grpc::MakeChannelArgumentOption(GRPC_ARG_KEEPALIVE_TIMEOUT_MS, 5000));

        // 註冊服務
        builder.RegisterService(this);

        // 建置並啟動伺服器
        grpc_server_ = builder.BuildAndStart();
        if (!grpc_server_) {
            throw std::runtime_error("Failed to build and start gRPC server");
        }

        // 設定健康檢查狀態
        auto health_service = grpc_server_->GetHealthCheckService();
        if (health_service) {
            health_service->SetServingStatus(svc_name_, true);
        }

        is_stop_ = false;

        spdlog::info("gRPC Server start success at {}!", addr_);

        grpc_server_->Wait();

    } catch (const std::exception& e) {
        spdlog::error("Failed to start gRPC Server: {}", e.what());
        throw;
    }
}

// 關閉 gRPC 伺服器
void CacheGrpcServer::Stop() {
    is_stop_ = true;
    if (etcd_register_) {
        etcd_register_->Unregister();
        etcd_register_.reset();
    }
    if (grpc_server_) {
        grpc_server_->Shutdown();
        grpc_server_.reset();
    }
    spdlog::info("gRPC Server {} stopped.", addr_);
}

// TODO 實作載入 TLS 憑證
auto CacheGrpcServer::LoadTLSCredentials(const std::string& cert_file, const std::string& key_file)
    -> std::shared_ptr<grpc::ServerCredentials> {
    return grpc::SslServerCredentials(grpc::SslServerCredentialsOptions{});
}

}  // namespace HashRingcache
