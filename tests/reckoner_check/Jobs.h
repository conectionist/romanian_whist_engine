#ifndef ROMANIAN_WHIST_RECKONER_CHECK_JOBS_H
#define ROMANIAN_WHIST_RECKONER_CHECK_JOBS_H

#include <atomic>
#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace romanian_whist::check
{
// Calls work(i) once for every i below `count`, on `threads` threads. A worker takes the next
// index from a shared counter and the job writes only to its own slot, so what the jobs produce
// does not depend on the thread count. `progress` is called after each job with how many are done,
// one call at a time.
//
// An exception in a job stops the others from starting new jobs, and comes out of here as a
// std::runtime_error holding the first message. Letting it leave a thread would end the process.
inline void runJobs(std::size_t count, unsigned threads,
                    const std::function<void(std::size_t)>& work,
                    const std::function<void(std::size_t)>& progress = {})
{
    std::atomic<std::size_t> next{ 0 };
    std::atomic<bool> failed{ false };
    std::mutex mutex;
    std::string firstError;
    std::size_t done = 0;

    const auto fail = [&](const std::string& message)
    {
        const std::lock_guard<std::mutex> lock(mutex);

        if(!failed.load())
            firstError = message;

        failed.store(true);
    };

    const auto worker = [&]
    {
        while(!failed.load())
        {
            const std::size_t index = next.fetch_add(1);

            if(index >= count)
                return;

            try
            {
                work(index);

                const std::lock_guard<std::mutex> lock(mutex);
                ++done;

                if(progress)
                    progress(done);
            }
            catch(const std::exception& error)
            {
                fail(error.what());
            }
            catch(...)
            {
                fail("an unknown error");
            }
        }
    };

    if(threads <= 1)
    {
        worker();
    }
    else
    {
        std::vector<std::thread> pool;

        try
        {
            for(unsigned i = 0; i < threads; ++i)
                pool.emplace_back(worker);
        }
        catch(const std::exception& error)
        {
            fail(std::string("cannot start a thread: ") + error.what());
        }

        for(std::thread& thread : pool)
            thread.join();
    }

    if(failed.load())
        throw std::runtime_error(firstError);
}

} // namespace romanian_whist::check

#endif
