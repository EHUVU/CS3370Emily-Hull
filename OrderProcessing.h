// Emily Hull

#pragma once

#include <thread>
#include <mutex>
#include <queue>
#include <atomic>
#include <vector>
#include <condition_variable>
#include <unordered_set>
#include <stop_token>

class OrderProcessing
{
    private:
        /*
        I created structs for these because it makes it easier for me to understand.
        */
        struct Order
        {
            int id;
            int region;
            double amount;
        };

        struct Region
        {
            std::string name;
            int count;
            double amount;
        };

        static inline Region regions[5]{
            {"West", 0, 0.0},
            {"Central", 0, 0.0},
            {"East", 0, 0.0},
            {"North", 0, 0.0},
            {"South", 0, 0.0},
        };

        static inline std::queue<Order> firstQueue;
        static inline std::queue<Order> filteredQueue;
        static inline std::atomic<int> nextId{1};
        static inline std::mutex m1;
        static inline std::atomic<bool> finish{false};
        static inline std::unordered_set<int> seenIds;
        static inline int valid = 0;
        static inline int invalid = 0;
        static inline std::condition_variable cv;
        static inline std::condition_variable cv2;
        static inline std::vector<std::jthread> processThreads;
        static inline std::vector<std::jthread> filterThreads;
        static inline std::vector<std::jthread> routerThreads;
        static void orderGenerator();
        static void filterThread();
        static void routerThread(std::stop_token stop, int threadId);
        static void printResults();

    public:
        void execute();
};