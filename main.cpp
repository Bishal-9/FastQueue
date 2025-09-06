#include "FastQueue.h"
#include <iostream>
#include <vector>
#include <string>
#include <thread>
#include <chrono>
#include <new>       // for placement new

// 10 MB global buffer, properly aligned
alignas(std::max_align_t) static char global_buffer[10 * 1024 * 1024];

void basic_test()
{
    std::cout << "=== Basic Test ===\n";

    // Initialize FastQueue in the buffer
    FastQueue* queue = reinterpret_cast<FastQueue*>(global_buffer);
    new (queue) FastQueue();

    QProducer producer(queue);
    QConsumer consumer(queue);

    std::string message = "Hello, FastQueue!";
    std::vector<std::byte> write_buf(message.size());
    std::memcpy(write_buf.data(), message.data(), message.size());

    std::vector<std::byte> read_buf(100);

    producer.Write(std::span<std::byte>(write_buf));
    int32_t n = consumer.TryRead(std::span<std::byte>(read_buf));
    std::string result(reinterpret_cast<char*>(read_buf.data()), n);

    std::cout << "Written: " << message << "\n";
    std::cout << "Read   : " << result << "\n";

    if (result == message)
        std::cout << "[PASS] Data matches\n";
    else
        std::cout << "[FAIL] Data mismatch\n";
}

void thread_test()
{
    std::cout << "\n=== Thread Test ===\n";

    // Reinitialize FastQueue
    FastQueue* queue = reinterpret_cast<FastQueue*>(global_buffer);
    new (queue) FastQueue();

    constexpr int COUNT = 5;
    std::atomic<int> received{0};

    // Producer thread
    std::thread prod([&]() {
        QProducer producer(queue);
        for (int i = 0; i < COUNT; ++i) {
            std::string msg = "Msg#" + std::to_string(i);
            std::vector<std::byte> buf(msg.size());
            std::memcpy(buf.data(), msg.data(), msg.size());
            producer.Write(std::span<std::byte>(buf));
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    });

    // Consumer thread
    std::thread cons([&]() {
        QConsumer consumer(queue);
        std::vector<std::byte> buf(100);
        while (received.load() < COUNT) {
            int32_t n = consumer.TryRead(std::span<std::byte>(buf));
            if (n > 0) {
                std::string msg(reinterpret_cast<char*>(buf.data()), n);
                std::cout << "Received: " << msg << "\n";
                ++received;
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    });

    prod.join();
    cons.join();

    if (received.load() == COUNT)
        std::cout << "[PASS] Thread test completed\n";
    else
        std::cout << "[FAIL] Thread test incomplete\n";
}

int main()
{
    basic_test();
    thread_test();
    return 0;
}
