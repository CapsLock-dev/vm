#include <catch2/catch_test_macros.hpp>
#include "parser/arena_allocator.hpp"
#include <list>

TEST_CASE("Single allocation", "[arena_alloc]") {
    using namespace parser;
    ArenaAllocator arena{20};
    int* a = arena.create<int>(10);
    REQUIRE(*a == 10);
}

TEST_CASE("Linear allocation", "[arena_alloc]") {
    using namespace parser;
    ArenaAllocator arena{5000};
    std::vector<int*> vec{};
    for (int i=0; i<1000; ++i) {
        int* a = arena.create<int>(i);
        vec.push_back(a);
    }    
    for (size_t i=0; i<1000; ++i) {
        int* a = vec[i];
        REQUIRE(*a == i);
    }    
}

TEST_CASE("Reallocation", "[arena_alloc]") {
    using namespace parser;
    ArenaAllocator arena{1000};
    std::vector<int*> vec{};
    for (int i=0; i<1000; ++i) {
        int* a = arena.create<int>(i);
        vec.push_back(a);
    }    
    for (size_t i=0; i<1000; ++i) {
        int* a = vec[i];
        REQUIRE(*a == i);
    }    
}

TEST_CASE("Destructor call", "[arena_alloc]") {
    using namespace parser;
    static int aaa=100;
    static int bbb=100;
    {
        ArenaAllocator arena{5000};
        struct A{
            A() {};
            ~A() {aaa = 0;}
        };
        struct B{
            B(int b): m_bb(b) {};
            ~B() {bbb = m_bb;}
            int m_bb;
        };
        A* a = arena.create<A>();
        B* b = arena.create<B>(11);
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
    }
    REQUIRE(aaa == 0);
    REQUIRE(bbb == 11);
}

TEST_CASE("Alignment", "[arena_alloc]") {
    using namespace parser;
    struct A {
        A(int a, char b): m_a{a}, m_b{b} {}
        int m_a;
        char m_b;
    };
    ArenaAllocator arena{1000};
    std::list<A*> a_list{};
    for (char i=0; i<100; ++i) {
        A* a = arena.create<A>(i, i);
        a_list.push_back(a);
    }
    char i=0;
    for (auto it=a_list.begin(); it!=a_list.end(); it++) {
        A* a = *it; 
        REQUIRE(a->m_a == i);
        REQUIRE(a->m_b == i);
        ++i;
    }
}
