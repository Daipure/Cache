# HashRingcache-CPP

【代碼隨想錄知識星球】專案分享-分散式快取專案

HashRingcache 是一個分散式快取系統，基於一致性雜湊演算法實作資料分片，確保負載均衡，採用 LRU（最近最少使用）快取淘汰演算法；使用 gRPC 進行節點間高效通訊，並基於 etcd 實作服務註冊與發現，即時監控叢集狀態變化。該專案使用 conan 作為套件管理工具，使用 CMake 作為專案的建置工具。

## 執行環境

- Ubuntu 22.04 (Docker)
- GCC 11.4 (use C++ 17)
- CMake 3.22.1
- Conan 2.16.1

## 專案依賴

- gflags / 2.2.2
- gtest / 1.16.0
- protobuf / 3.21.12
- grpc / 1.54.3
- etcd-cpp-apiv3 / 0.15.4
- fmt / 11.1.3
- spdlog / 1.15.1
- cpp-httplib / 0.20.1
- nlohmann_json / 3.12.0

該專案使用 [conan](https://conan.io/) 作為依賴管理工具，在設定該專案時需確保目前系統上安裝了 conan。

> 專案 v2 版本不使用 vcpkg 了是因為其無法下載 etcd-cpp-apiv3，為了方便管理第三方函式庫就只使用了 conan。

## 資料流程

當有用戶端請求 HashRingcache node 中的資料時：

1. 本地尋找: 首先檢查本地 LRU 快取
2. 節點路由: 使用一致性雜湊確定負責節點
3. 遠端取得: 透過 gRPC 向目標節點請求資料
4. 資料來源回退: 如果快取未命中，從原始資料來源載入
5. 快取更新: 將資料儲存到本地快取以供後續使用

示意架構圖如下：

![alt text](image.png)

## 致謝

1. 本專案參考了 [geektutu/7days-golang](https://github.com/geektutu/7days-golang) 專案，感謝其作者提供的 [教程](https://geektutu.com/post/geecache.html) 和程式碼範例。
2. 專案第二版參考了[【代碼隨想錄知識星球】專案分享-快取系統（Go）](https://github.com/youngyangyang04/KamaCache-Go)

## 專案結構

```
.
|-- .vscode
|   `-- launch.json
|-- example
|   |-- CMakeLists.txt
|   `-- example.cpp
|-- src
|   |-- cache
|   |   `-- lru.cpp
|   |-- consistent_hash
|   |   `-- consistent_hash.cpp
|   |-- group
|   |   `-- group.cpp
|   |-- include
|   |   `-- HashRingcache
|   |       |-- cache.h
|   |       |-- consistent_hash.h
|   |       |-- group.h
|   |       |-- grpc_server.h
|   |       |-- peer.h
|   |       |-- registry.h
|   |       `-- singleflight.h
|   |-- peer
|   |   |-- peer.cpp
|   |   `-- peer_picker.cpp
|   |-- proto
|   |   |-- HashRingcache.grpc.pb.cc
|   |   |-- HashRingcache.grpc.pb.h
|   |   |-- HashRingcache.pb.cc
|   |   |-- HashRingcache.pb.h
|   |   `-- HashRingcache.proto
|   |-- registry
|   |   `-- registry.cpp
|   |-- server
|   |   `-- grpc_server.cpp
|   |-- http_gateway.cpp
|   |-- node.cpp
|   `-- CMakeLists.txt
|-- test
|   |-- CMakeLists.txt
|   |-- test_consistent_hash.cpp
|   |-- test_group.cpp
|   `-- test_lru.cpp
|-- .clang-format
|-- .gitignore
|-- CMakeLists.txt
|-- CMakePresets.json
|-- conanfile.txt
|-- image.png
|-- LICENSE
`-- README.md
```

## 本地執行

專案中使用的第三方函式庫 `etcd-cpp-apiv3` 中依賴的 `libsystemd/255`，而這個版本的 libsystemd 在高版本的 Linux Kernel 上有一個 bug：

```plain
Unknown filesystems defined in kernel headers:

Filesystem found in kernel header but not in filesystems-gperf.gperf: BCACHEFS_SUPER_MAGIC
Filesystem found in kernel header but not in filesystems-gperf.gperf: PID_FS_MAGIC
```

不過後面這個 bug 修復了，可以看[這裡](https://lore.kernel.org/buildroot/ZmGjGvRCN3GwWFhp@landeda/T/)。而我們使用的 Conan 倉庫中 etcd-cpp-apiv3 的最新版本還是依賴了 libsystemd/255。

因此如果繼續使用 Conan 作為套件管理器的話，就需要使用低版本的核心（6.8及以下），這裡我使用的是 Ubuntu22.04，核心版本為 5.15，可以使用虛擬機器或者 Docker。專案給出了 Dockerfile，能比較方便的建置出映像，這裡在下一章會有說明。

### 專案建置

1. 使用 conan 的 CMake 設定:

    在專案根目錄下執行：

    ```sh
    conan install . --build=missing -s build_type=<Debug|Release>
    ```

    Debug 和 Release 取決於您的選擇。

2. 設定專案：

    ```sh
    # cmake >= 3.23 
    cmake --preset conan-debug
    # cmake < 3.23
    cmake -DCMAKE_TOOLCHAIN_FILE=build/Release/generators/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Debug -S . -B build -G Ninja
    ```

    可依照您的需求將命令中的 debug(Debug) 換成 release(Release)

3. 建置專案：

    ```sh
    cmake --build build [--target <target>]
    ```

完成後，在 `src/proto` 目錄下會產生 `src/proto/HashRingcache.proto` 相關的 pb 和 grpc 檔案：

- HashRingcache.grpc.pb.cc
- HashRingcache.grpc.pb.h
- HashRingcache.pb.cc
- HashRingcache.pb.h

在 build/bin 目錄下會產生可執行程式，其中

- `HashRingcachenode` 為節點實例
- `HashRingcachegateway` 為網關伺服器

### 啟動 etcd

```sh
docker run -d --name etcd \
        -p 2379:2379 \
        quay.io/coreos/etcd:v3.5.0 \
        etcd --advertise-client-urls http://0.0.0.0:2379 \
        --listen-client-urls http://0.0.0.0:2379
```

### 執行

在不同終端啟動：

```sh
./build/bin/HashRingcachenode --port=8001 --node=A
./build/bin/HashRingcachenode --port=8002 --node=B
./build/bin/HashRingcachenode --port=8003 --node=C

./build/bin/HashRingcachegateway
```

## Docker 執行

### 建置映像  

```sh
docker build -t HashRingcache:latest .
```

> PS：如果建置時間長或失敗，可以考慮使用本地網路和代理：  
> `docker build --network host --build-arg HTTP_PROXY=http://your-proxy:port --build-arg HTTPS_PROXY=http://your-proxy:port -t HashRingcache:latest .`

建置映像時需要安裝依賴，編譯第三方函式庫，可以喝杯☕慢慢等待~

### 單節點執行  

**啟動 etcd**： 

可以使用 Go 版本文件中 etcd 的啟動方式：  

```sh
docker run -d --name etcd \
  -p 2379:2379 \
  quay.io/coreos/etcd:v3.5.0 \
  etcd --advertise-client-urls http://0.0.0.0:2379 \
  --listen-client-urls http://0.0.0.0:2379
```

也可以在自己電腦上安裝 etcd 來啟動。  

**啟動一個 HashRingcache node**：

```sh
docker run -d \
  --name HashRingcache-node \
  -p 8001:8001 \
  --network host \
  HashRingcache:latest \
  /app/bin/HashRingcachenode --port=8001 --node=A
```

### 多節點叢集  

使用 Docker Compose 一鍵啟動叢集：  

```sh
# 啟動整個叢集（包含 etcd + 3個節點 + 網關）  
docker compose up -d  
```

可以透過 ps 查看服務狀態， log 命令查看節點和網關的日誌：  

```sh
# 查看服務狀態  
docker compose ps  

# 查看日誌  
docker compose logs -f  
```

結束任務，刪除容器：  

```sh
# 停止服務  
docker compose down  
```

## 使用 curl 存取服務  

啟動服務後，可以透過本機的 9000 連接埠來存取服務：  

1. Get  

```sh
curl http://127.0.0.1:9000/api/cache/test/Kerolt  
# 輸出：{"group":"test","key":"Kerolt","value":"370"}⏎  
```

2. Set  

```sh
$ curl -X POST http://127.0.0.1:9000/api/cache/test/Kerolt -d 'value=1219'     
# 輸出：{"group":"test","key":"Kerolt","success":true,"value":"value=1219"}⏎  
```

3. Delete

```sh
$ curl -X DELETE http://localhost:9000/api/cache/test/Kerolt  
# 輸出：{"deleted":true,"group":"test","key":"Kerolt"}⏎  
```

## 核心元件

### LRU Cache 本地快取

`Cache` 元件管理本地儲存的快取資料，底層採用 LRU 演算法

- 提供執行緒安全的快取存取
- 管理統計資訊（命中、未命中）

### Group 快取群組

`Group` 是快取的邏輯命名空間，**是快取操作的主要介面**。外部可透過 rpc 來使用快取節點，Group 會去執行對應的操作。

主要職責：

- 管理快取資料的邏輯命名空間
- 協調本地快取和遠端節點之間的存取
- 處理快取操作（Get、Set、Delete）
- 使用 singleflight 模式防止快取擊穿

### 一致性雜湊

使用一致性雜湊確定哪個節點負責哪個鍵，確保鍵值的均勻分佈，並在新增或移除節點時最小化重新分佈。

### PeerPicker 節點選擇器

節點管理系統使節點能夠相互通訊，使用一致性雜湊分佈鍵值，並監聽 etcd 的鍵值對變化。

### gRPC Server

每個節點都會跑一個 gRPC server，每個節點既是一個用戶端也是伺服器端。

- 處理其他節點的請求（其他節點在沒有快取某些鍵的時候會存取含有這個鍵的節點）
- 向服務註冊中心（etcd）註冊自己
- 管理伺服器生命週期

### 服務註冊與發現

專案使用 etcd 進行服務發現。每個節點啟動時向 etcd 註冊自己（透過 gRPC Server），同時節點透過監聽 etcd 變化發現可用的 peer 節點。

### 網關服務

HTTP 網關透過 etcd 自動發現可用的快取節點，並透過 gRPC 與它們通訊，為外部用戶端提供標準的 REST API 介面

## 授權條款

該專案使用 MIT 授權條款，詳情見 [LICENSE](LICENSE) 檔案。