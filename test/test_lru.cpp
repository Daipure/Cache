#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "HashRingcache/cache.h"

TEST(LRUCacheTest, TestGet) {
    HashRingcache::LRUCache cache{100, nullptr};
    auto ret = cache.Get("1");
    EXPECT_EQ(ret, std::nullopt);

    cache.Set("abcdefg", HashRingcache::ByteView{"abcdefg"});
    ret = cache.Get("abcdefg");
    EXPECT_NE(ret, std::nullopt);
    EXPECT_EQ(ret.value().ToString(), "abcdefg");

    cache.Set("11", HashRingcache::ByteView{"22"});
    ret = cache.Get("11");
    EXPECT_NE(ret, std::nullopt);
    EXPECT_EQ(ret.value().ToString(), "22");

    cache.Set("123456789", HashRingcache::ByteView{"123456789"});
    ret = cache.Get("123456789");
    EXPECT_NE(ret, std::nullopt);
    EXPECT_EQ(ret.value().ToString(), "123456789");
}

TEST(LRUCacheTest, TestRemoveOldest) {
    HashRingcache::LRUCache cache{40, nullptr};
    cache.Set("12345", HashRingcache::ByteView{"abcde"});
    cache.Set("67890", HashRingcache::ByteView{"fghij"});
    cache.Set("xxxxx", HashRingcache::ByteView{"11111"});
    cache.Set("yyyyy", HashRingcache::ByteView{"22222"});

    // 這個時候應該已經滿了
    // 再加入新的快取，原來最舊的快取 {"12345", "abcde"} 會被淘汰
    cache.Set("zzzzz", HashRingcache::ByteView{"33333"});

    auto ret = cache.Get("12345");
    EXPECT_EQ(ret, std::nullopt);

    ret = cache.Get("67890");
    EXPECT_EQ(ret.value().ToString(), "fghij");
}

TEST(LRUCacheTest, TestEvictedFunc) {
    std::vector<HashRingcache::Entry> kvs;
    auto evicted_func = [&](std::string key, const HashRingcache::ByteView& value) {
        std::cout << "test evicted function...\n";
        kvs.emplace_back(HashRingcache::Entry{key, value});
    };
    HashRingcache::LRUCache cache{10, evicted_func};

    // 容量只有 10，也就是在完成下面四次插入後，key1 和 k2 會被淘汰
    cache.Set("key1", HashRingcache::ByteView{"123456"});
    cache.Set("k2", HashRingcache::ByteView{"v2"});
    cache.Set("k3", HashRingcache::ByteView{"v3"});
    cache.Set("k4", HashRingcache::ByteView{"v4"});

    std::vector<HashRingcache::Entry> expected{{"key1", HashRingcache::ByteView{"123456"}}, {"k2", HashRingcache::ByteView{"v2"}}};
    EXPECT_EQ(kvs, expected);
}
