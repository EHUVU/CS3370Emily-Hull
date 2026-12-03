//Emily Hull

#include "OrderProcessing.h"
#include <cstddef>
#include <iostream>
#include <random>
#include <fstream>
#include <string>
#include <exception>
#include <cmath>
#include <iomanip>
/*
REFELCTION:

I learned about random_device, mt19937, uniform_int_distribution and the handling of threads. The biggest struggle of this assignment
was writing the function for the router threads and understanding the condition_variable. I also originally had all of these
using just lock_guard and didn't understand what was different between the two. Lock guard cannot be unlocked manually and
the router threads need unique lock to be manually unlocked and locked for the condition variable to work and also allow other
threads to work on a different section.
*/

/*
    Generates a random order struct, pushes to the first, unfiltered queue.
*/
void OrderProcessing::orderGenerator()
{
    std::random_device rand;
    std::mt19937 gen(rand());

    std::uniform_int_distribution randReg(0, 4);
    std::uniform_real_distribution randAmt(10.0, 500.0);

    for (std::size_t i = 0; i < 200; ++i)
    {

        Order order;
        order.id = nextId++;
        int region = randReg(gen);
        double amount = randAmt(gen);
        order.amount = std::round(amount * 100.0) / 100.0;
        order.region = region;

        try
        {
            {
                std::lock_guard<std::mutex> lock(m1);
                firstQueue.push(order);
            }

            cv.notify_one();
        }
        catch (const std::exception &e)
        {
            std::cerr << "Error pushing order #" << order.id << ": " << e.what() << std::endl;
        }
    }
}

/*
    Waits for an order to enter the queue, grabs the order, pops it and checks to see if the id already exists by looking
    at the set of seenIds. Also checks for orders under $150 and negative order ids. If this is the case, it increments the invalid counter.
    If the order is valid, it pushes to the filtered queue, increments valid and notifies the router threads.
*/
void OrderProcessing::filterThread()
{
    while (true)
    {
        std::unique_lock<std::mutex> lock(m1);
        cv.wait(lock, []
                { return !firstQueue.empty() || finish.load(); });

        if (firstQueue.empty() && finish.load())
        {
            break;
        }

        Order order = firstQueue.front();
        firstQueue.pop();
        try
        {
            if (seenIds.contains(order.id) || order.amount < 150.0 || order.id < 0)
            {
                invalid++;
            }
            else
            {
                seenIds.insert(order.id);
                filteredQueue.push(order);
                valid++;
                cv2.notify_all();
            }
        }
        catch (const std::exception &e)
        {
            std::cerr << "Error pushing order to filtered queue #" << order.id << ": " << e.what() << std::endl;
        }
    }
}

/*
    Waits for the matching regional order value, pops from the filtered queue and writes to the corresponding regional file. Handles
    file exceptions by storing them in a pending queue and retrying the file operation.
*/
void OrderProcessing::routerThread(std::stop_token stop, int threadId)
{
    std::string filename = "region_" + std::to_string(threadId) + ".txt";
    std::ofstream outFile;
    outFile.exceptions(std::ios::failbit | std::ios::badbit);

    std::queue<Order> pending;
    bool init = false;

    try
    {
        outFile.open(filename);
        init = true;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Cannot open file " << filename << ": " << e.what() << std::endl;
    }
    for (;;)
    {
        std::unique_lock<std::mutex> lock(m1);
        bool ready = cv2.wait_for(lock, std::chrono::milliseconds(500), [&]
                                  { return (!filteredQueue.empty() && filteredQueue.front().region == threadId) || (filteredQueue.empty() && stop.stop_requested()); });

        bool halt = filteredQueue.empty() && stop.stop_requested();
        if (ready && !halt)
        {
            Order order = filteredQueue.front();
            pending.push(order);
            filteredQueue.pop();

            lock.unlock();
            cv2.notify_all();

            regions[threadId].count++;
            regions[threadId].amount += order.amount;
        }
        else
        {
            lock.unlock();
        }

        try
        {
            if (!outFile.is_open())
            {
                outFile.clear();
                if (init)
                {
                    outFile.open(filename, std::ios::app);
                }
                else
                {
                    outFile.open(filename);
                    init = true;
                }
            }

            while (!pending.empty())
            {
                Order order = pending.front();

                outFile << "ORDER # " << order.id << ", AMOUNT: " << std::fixed << std::setprecision(2) << order.amount << '\n';

                outFile.flush();

                pending.pop();
            }
        }
        catch (const std::exception &e)
        {
            std::cerr << "Cannot write to file " << filename << ": " << e.what() << std::endl;

            try
            {
                if (outFile.is_open())
                {
                    outFile.close();
                }
            }
            catch (const std::exception &e)
            {
                std::cerr << "Cannot close file " << filename << ": " << e.what() << std::endl;
            }

            if(!pending.empty()){
                std::cerr << filename << " Unwritten orders: " << pending.size() << std::endl;
            }
        }

        if(halt){
            break;
        }
    }
}

/*
    Prints the valid, invalid and total revenue for each region.
*/
void OrderProcessing::printResults()
{
    for (std::size_t i = 0; i < 5; ++i)
    {
        std::cout << "Region " << i << "(" << regions[i].name << "): " << regions[i].count << " orders, Total Revenue: $" << std::fixed << std::setprecision(2) << regions[i].amount << std::endl;
    }
    std::cout << "Total Valid Orders: " << valid << std::endl;
    std::cout << "Total Invalid Orders: " << invalid << std::endl;
    std::cout << "Pipeline processing completed successfully. " << std::endl;
}

/*
    Places threads in their own vectors. Waits for each thread section to finish before shutting down. Prints the results
    once every thread is done.
*/
void OrderProcessing::execute()
{
    for (std::size_t i = 0; i < 5; ++i)
    {
        processThreads.emplace_back(orderGenerator);
    }

    for (std::size_t i = 0; i < 4; ++i)
    {
        filterThreads.emplace_back(filterThread);
    }

    for (std::size_t i = 0; i < 5; ++i)
    {
        routerThreads.emplace_back(routerThread, i);
    }

    for (auto &thread : processThreads)
    {
        thread.join();
    }

    {
        std::lock_guard<std::mutex> lock(m1);
        finish = true;
    }
    cv.notify_all();

    for (auto &thread : filterThreads)
    {
        thread.join();
    }

    {
        std::lock_guard<std::mutex> lock(m1);

        for (auto &thread : routerThreads)
        {
            thread.request_stop();
        }
    }

    cv2.notify_all();

    for (auto &thread : routerThreads)
    {
        thread.join();
    }

    printResults();
}