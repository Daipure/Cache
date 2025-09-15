#include <chrono>
#include <csignal>
#include <exception>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <fmt/base.h>
#include <fmt/core.h>
#include <gflags/gflags.h>
#include <spdlog/spdlog.h>

#include "HashRingcache/cache.h"
#include "HashRingcache/group.h"
#include "HashRingcache/grpc_server.h"
#include "HashRingcache/peer.h"

using namespace HashRingcache;

DEFINE_int32(port, 8001, "節點連接埠");
DEFINE_string(node, "A", "節點識別碼");
DEFINE_string(etcd_endpoints, "http://127.0.0.1:2379", "etcd位址");

// 模擬資料庫
std::unordered_map<std::string, std::string> db = {
    {"Tom", "400"}, {"Kerolt", "370"},  {"Jack", "296"},  {"Alice", "320"},
    {"Bob", "280"}, {"Charlie", "410"}, {"Diana", "390"}, {"Eve", "310"},
};

std::function<void(int)> handler_wrapper;
void HandleCtrlC(int signum) { handler_wrapper(signum); }

int main(int argc, char** argv) {
    gflags::ParseCommandLineFlags(&argc, &argv, true);

    spdlog::set_level(spdlog::level::debug);
    spdlog::set_pattern("[HashRingcachenode][%^%l%$] %v");

    std::string addr = "localhost:" + std::to_string(FLAGS_port);
    std::string service_name = "HashRingcache";
    spdlog::info("[node{}] start at: {}", FLAGS_node, addr);

    try {
        // 建立節點，同時註冊到 etcd
        ServerOptions opts;
        opts.etcd_endpoints = {FLAGS_etcd_endpoints};
        auto node = std::make_unique<CacheGrpcServer>(addr, service_name, opts);
        spdlog::info("[node{}] server created successfully", FLAGS_node);

        // 啟動節點
        std::thread server_thread{[&] {
            spdlog::info("[node{}] starting service...", FLAGS_node);
            try {
                node->Start();
            } catch (const std::exception& e) {
                spdlog::info("[node{}] failed to start service: {}", FLAGS_node, e.what());
                std::exit(1);
            }
        }};

        // 註冊 Ctrl+C 訊號處理器用來優雅關閉服務
        handler_wrapper = [&](int signal) {
            if (signal == SIGINT) {
                spdlog::info("[node{}] received Ctrl+C signal, shutting down service...", FLAGS_node);
                if (node) {
                    node->Stop();
                }
                spdlog::info("[node{}] service stopped", FLAGS_node);
                // 不直接 exit，而是要等其他工作執行緒完成清理工作
            }
        };
        signal(SIGINT, HandleCtrlC);

        std::this_thread::sleep_for(std::chrono::seconds(5));  // 等待伺服器啟動

        // 建立快取群組
        auto& group = MakeCacheGroup("test", 2 << 20, [&](const std::string& key) -> ByteViewOptional {
            if (db.find(key) != db.end()) {
                spdlog::info(">_< search [{}] from db\n", key);
                return ByteView{db[key]};
            }
            spdlog::info(">_< Uh oh, there is not found [{}]\n", key);
            return std::nullopt;
        });

        // 為 cache group 註冊節點選擇器
        group.RegisterPeerPicker(std::make_unique<PeerPicker>(addr, service_name, FLAGS_etcd_endpoints));
        spdlog::info("[node{}] peer picker registered successfully", FLAGS_node);
        spdlog::info("[node{}] service running, press Ctrl+C to exit...", FLAGS_node);

        // 等待伺服器執行緒
        if (server_thread.joinable()) {
            server_thread.join();
        }

    } catch (const std::exception& e) {
        spdlog::error("[node{}] exception occurred: {}", FLAGS_node, e.what());
        std::exit(1);
    }

    return 0;
}
