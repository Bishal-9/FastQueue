
#ifndef FASTQUEUE_H
#define FASTQUEUE_H

#include <atomic>
#include <cstddef>
#include <span>
#include <cstring>  // Added for memcpy
#include <cassert>  // Added for assert functionality
#include <iostream>

constexpr std::size_t CACHE_LINE_SIZE = 64;
constexpr std::size_t QUEUE_SIZE = 10 * 1024 * 1024;

// Added EXPECT macro
#define EXPECT(condition, message) assert((condition) && (message))

struct FastQueue
{
    // Both the Counters are written by the Producer, read by the Consumer(s).
    // Before/After a Write operation, both counters contain the same value.

    // [WriteCounter, ReadCounter] defines the area where data can be read.
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> m_read_counter{0};

    // [ReadCounter, WriteCounter] defines the area where data is being written to
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> m_write_counter{0};

    // Number of bytes written in this queue
    alignas(CACHE_LINE_SIZE) uint8_t m_buffer[0];
};

struct QProducer
{
    // Added missing member variables
    FastQueue* mQ;
    uint64_t m_local_counter;
    uint8_t* m_next_element;

    // Added constructor
    QProducer(FastQueue* queue) : mQ(queue), m_local_counter(0) {
        m_next_element = queue->m_buffer;
    }

    void Write(std::span<std::byte> buffer);
};

struct QConsumer
{
    // Added missing member variables
    FastQueue* mQ;
    uint64_t m_local_counter;
    uint8_t* m_next_element;

    // Added constructor
    QConsumer(FastQueue* queue) : mQ(queue), m_local_counter(0) {
        m_next_element = queue->m_buffer;
    }

    int32_t TryRead(std::span<std::byte> buffer);  // returns #bytes read, 0 if nothing to read
};

void QProducer::Write(std::span<std::byte> buffer)
{
    const int32_t size = static_cast<int32_t>(buffer.size());
    const int32_t payload_size = sizeof(int32_t) + buffer.size();
    m_local_counter += payload_size;

    mQ -> m_write_counter.store(m_local_counter, std::memory_order_release);

    std::memcpy(m_next_element, &size, sizeof(int32_t));
    std::memcpy(m_next_element + sizeof(int32_t), buffer.data(), buffer.size());

    mQ -> m_read_counter.store(m_local_counter, std::memory_order_release);

    m_next_element += payload_size;
}

int32_t QConsumer::TryRead(std::span<std::byte> buffer)
{
    if (m_local_counter == mQ -> m_read_counter.load(std::memory_order_acquire))
        return 0;

    int32_t size;
    std::memcpy(&size, m_next_element, sizeof(int32_t));

    int32_t write_counter = mQ -> m_write_counter.load(std::memory_order_acquire);
    EXPECT(write_counter - m_local_counter <= QUEUE_SIZE, "Queue Overflow");
    EXPECT(size <= static_cast<int32_t>(buffer.size()), "Buffer isn't large enough");

    std::memcpy(buffer.data(), m_next_element + sizeof(int32_t), size);

    const int32_t payload_size = sizeof(int32_t) + size;
    m_local_counter += payload_size;
    m_next_element += payload_size;

    write_counter = mQ -> m_write_counter.load(std::memory_order_acquire);
    EXPECT(write_counter - m_local_counter <= QUEUE_SIZE, "Queue Overflow");

    return size;  // also add this return
}

#endif //FASTQUEUE_H
