# 尋找 protoc 編譯器
if(CMAKE_CROSSCOMPILING)
    find_program(PROTOC_EXE protoc)
    find_program(GRPC_CPP_PLUGIN_EXE grpc_cpp_plugin)
else()
    set(PROTOC_EXE $<TARGET_FILE:protobuf::protoc>)
    set(GRPC_CPP_PLUGIN_EXE $<TARGET_FILE:gRPC::grpc_cpp_plugin>)
endif()

# 定義產生的檔案路徑和 proto 檔案的位置
set(PROTO_FILE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/proto)
set(PROTO_FILE_NAME "${PROTO_FILE_DIR}/HashRingcache.proto")
file(MAKE_DIRECTORY ${PROTO_FILE_DIR}) # 建立 PROTO_FILE_DIR 目錄
set(PROTO_CPP_FILE ${PROTO_FILE_DIR}/HashRingcache.pb.cc)
set(PROTO_HDR_FILE ${PROTO_FILE_DIR}/HashRingcache.pb.h)
set(GRPC_CPP_FILE ${PROTO_FILE_DIR}/HashRingcache.grpc.pb.cc) # gRPC 產生的 .cc
set(GRPC_HDR_FILE ${PROTO_FILE_DIR}/HashRingcache.grpc.pb.h) # gRPC 產生的 .h
get_filename_component(PROTO_FILE "${PROTO_FILE_DIR}/HashRingcache.proto" ABSOLUTE)
get_filename_component(PROTO_FILE_PATH "${PROTO_FILE}" PATH)

# 產生 *.pb.cc *.pb.h *.grpc.pb.h *.grpc.pb.cc
add_custom_command(
    COMMAND
        ${PROTOC_EXE} ARGS --grpc_out ${PROTO_FILE_DIR} --cpp_out
        ${PROTO_FILE_DIR} -I ${PROTO_FILE_PATH}
        --plugin=protoc-gen-grpc="${GRPC_CPP_PLUGIN_EXE}" "${PROTO_FILE}"
    OUTPUT ${PROTO_CPP_FILE} ${PROTO_HDR_FILE} ${GRPC_CPP_FILE} ${GRPC_HDR_FILE}
    DEPENDS ${PROTO_FILE})

# 將產生的 proto 相關的 cpp 檔案建置成一個函式庫
add_library(HashRingcache_proto STATIC ${PROTO_CPP_FILE} ${PROTO_HDR_FILE}
                                ${GRPC_CPP_FILE} ${GRPC_HDR_FILE})
target_link_libraries(HashRingcache_proto PUBLIC protobuf::protobuf grpc::grpc)

file(GLOB_RECURSE HASHINGCACHE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
list(REMOVE_ITEM HASHINGCACHE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/http_gateway.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/node.cpp")

# http 網關伺服器
add_executable(HashRingcachegateway ${HASHINGCACHE_SRC}
                        "${CMAKE_CURRENT_SOURCE_DIR}/http_gateway.cpp")
target_link_libraries(
    HashRingcachegateway
    HashRingcache_proto
    etcd-cpp-apiv3::etcd-cpp-apiv3
    fmt::fmt
    spdlog::spdlog
    gflags::gflags
    httplib::httplib
    nlohmann_json::nlohmann_json)

# 快取 node 節點
add_executable(HashRingcachenode ${HASHINGCACHE_SRC} "${CMAKE_CURRENT_SOURCE_DIR}/node.cpp")
target_link_libraries(HashRingcachenode HashRingcache_proto etcd-cpp-apiv3::etcd-cpp-apiv3
                      fmt::fmt spdlog::spdlog gflags::gflags)