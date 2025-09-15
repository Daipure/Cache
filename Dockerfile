# 使用 Ubuntu 22.04 作為基礎映像
FROM ubuntu:22.04

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    ninja-build \
    gcc \
    g++ \
    git \
    wget \
    curl \
    python3 \
    python3-pip \
    pkg-config

# 安裝 Conan 套件管理器
RUN pip3 install --upgrade pip && pip3 install conan==2.16.1

# 建立工作目錄
WORKDIR /app

# 複製專案檔案
COPY . .

# 建立 Conan profile 並偵測系統設定
RUN conan profile detect --force

# 安裝依賴並產生建置檔案
RUN conan install . --build=missing -s build_type=Release

# 設定 CMake 專案
RUN cmake -DCMAKE_TOOLCHAIN_FILE=build/Release/generators/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release -S . -B build -G Ninja

# 建置專案
RUN cmake --build build

# 建立執行目錄
RUN mkdir -p /app/bin && \
    cp build/bin/HashRingcachegateway /app/bin/ && \
    cp build/bin/HashRingcachenode /app/bin/