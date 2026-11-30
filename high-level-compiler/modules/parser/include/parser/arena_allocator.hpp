#pragma once
#include <cstddef>
#include <cstdlib>
#include <vector>
#include <memory>

namespace parser {

struct DestructorKeeper{
    void* obj;
    void (*func)(void*);
};

class ArenaAllocator{
public:
    explicit ArenaAllocator(size_t arena_size);
    ~ArenaAllocator();

    ArenaAllocator(ArenaAllocator& o) = delete;
    ArenaAllocator(ArenaAllocator&& o) = delete;
    ArenaAllocator& operator=(ArenaAllocator& o) = delete;
    ArenaAllocator& operator=(ArenaAllocator&& o) = delete;

    template <typename T, typename...Args>
    T* create(Args&&... args) {
        void* mem = alloc(sizeof(T), alignof(T));
        T* obj = new (mem) T(std::forward<Args>(args)...);
        m_destructors.emplace_back(obj, [](void* ptr){static_cast<T*>(ptr)->~T();});
        return obj;
    }

    void* alloc(size_t size, size_t align) {
        if (m_offset+size >= m_size) {
            std::byte* buffer = static_cast<std::byte*>(std::realloc(m_buffer, m_size*2)); 
            m_size *= 2;
            m_buffer = buffer;
        }
        size_t space = m_size-m_offset;
        void* ptr = static_cast<void*>(m_buffer+m_offset);
        std::align(align, size, ptr, space);
        m_offset += size;
        return ptr;
    }

    size_t get_size() const noexcept {return m_size;}
    size_t get_offset() const noexcept {return m_offset;}

private:
    size_t m_size;
    size_t m_offset=0;
    std::byte* m_buffer=nullptr;
    std::vector<DestructorKeeper> m_destructors;
};

} // namespace parser
