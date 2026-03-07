#include <iostream>
#include <vector>
#include <thread>
#include <memory>
#include <iomanip>
#include <atomic>
#include <queue>   // for std::queue
#include <mutex>   // for std::mutex and std::unique_lock
#include <ctime>   // for time()

#define SIMULATION_DURATION 10
#define SIMPLE_TASK_TYPE    0
#define COMPLEX_TASK_TYPE   1
#define TIMESTAMP_LIMIT     0xFFFFFF

template<typename T>
class ThreadSafeQueue {
private:
    std::queue<T> queue;
    std::mutex queue_lock;

public:
    void push(T value) {
        std::unique_lock<std::mutex> lock(queue_lock);
        queue.push(std::move(value));
        lock.unlock();
    }

    // keeps trying until something is in the queue
    T pop() {
        while (true) {
            std::unique_lock<std::mutex> lock(queue_lock);
            if (!queue.empty()) {
                T value = std::move(queue.front());
                queue.pop();
                lock.unlock();
                return value;
            }
            lock.unlock();
        }
    }

    size_t size() {
        std::unique_lock<std::mutex> lock(queue_lock);
        size_t curr_size = queue.size();
        lock.unlock();
        return curr_size;
    }

    // non-blocking pop used during shutdown so threads dont get stuck
    T pop_for_shutdown() {
        std::unique_lock<std::mutex> lock(queue_lock);
        if (queue.empty()) {
            lock.unlock();
            return nullptr;
        }
        T value = std::move(queue.front());
        queue.pop();
        lock.unlock();
        return value;
    }
};

class ITask {
public:
    virtual ~ITask() = default;
    virtual void process() = 0;
    virtual float getProcessedValue() const = 0;
    virtual uint8_t getTaskType() const = 0;
};

// SimpleTask: holds a float, process() doubles it
class SimpleTask : public ITask {
private:
    float input_value;
    float result;

public:
    SimpleTask(float val) {
        input_value = val;
        result = 0.0f;
    }

    void process() override {
        result = input_value * 2.0f;
    }

    float getProcessedValue() const override {
        return result;
    }

    uint8_t getTaskType() const override {
        return SIMPLE_TASK_TYPE;
    }
};

// ComplexTask: holds a list of ints, process() sums them
class ComplexTask : public ITask {
private:
    std::vector<int> nums;
    float result;

public:
    ComplexTask(std::vector<int> input_nums) {
        nums = input_nums;
        result = 0.0f;
    }

    void process() override {
        float sum = 0.0f;
        for (int i = 0; i < (int)nums.size(); i++) {
            sum += nums[i];
        }
        result = sum;
    }

    float getProcessedValue() const override {
        return result;
    }

    uint8_t getTaskType() const override {
        return COMPLEX_TASK_TYPE;
    }
};

class TaskGenerator {
private:
    ThreadSafeQueue<std::unique_ptr<ITask> >& task_queue_;
    std::atomic<bool>& shutdown_;
public:
    TaskGenerator(ThreadSafeQueue<std::unique_ptr<ITask> >& queue, std::atomic<bool>& shutdown)
        : task_queue_(queue), shutdown_(shutdown) {}

    void run() {
        srand(time(0));

        while (!shutdown_) {
            if (rand() % 2 == 0) {
                float random_val = (rand() % 1000) + 1.0f;
                task_queue_.push(std::make_unique<SimpleTask>(random_val));
            } else {
                // generate a ComplexTask with 10 to 15 random integers
                std::vector<int> nums;
                int list_size = (rand() % 6) + 10;
                for (int i = 0; i < list_size; i++) {
                    nums.push_back((rand() % 1000) + 1);
                }
                task_queue_.push(std::make_unique<ComplexTask>(nums));
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
};

class TaskProcessor {
private:
    ThreadSafeQueue<std::unique_ptr<ITask> >& task_queue_;
    ThreadSafeQueue<std::unique_ptr<ITask> >& processed_queue_;
    std::atomic<bool>& shutdown_;
public:
    TaskProcessor(ThreadSafeQueue<std::unique_ptr<ITask> >& t_queue, ThreadSafeQueue<std::unique_ptr<ITask> >& p_queue, std::atomic<bool>& shutdown)
        : task_queue_(t_queue), processed_queue_(p_queue), shutdown_(shutdown) {}

    void run() {
        while (!shutdown_) {
            std::unique_ptr<ITask> task = task_queue_.pop_for_shutdown();

            if (task == nullptr) {
                continue;
            }

            task->process();
            processed_queue_.push(std::move(task));
        }
    }
};

class PacketTransmitter {
private:
    ThreadSafeQueue<std::unique_ptr<ITask> >& processed_queue_;
    std::atomic<bool>& shutdown_;
public:
    PacketTransmitter(ThreadSafeQueue<std::unique_ptr<ITask> >& queue, std::atomic<bool>& shutdown)
        : processed_queue_(queue), shutdown_(shutdown) {}

    void run(std::ostream& os) {
        while (!shutdown_) {
            std::unique_ptr<ITask> task = processed_queue_.pop_for_shutdown();

            if (task == nullptr) {
                continue;
            }

            transmit(task, os);
        }
    }

    void transmit(const std::unique_ptr<ITask>& data, std::ostream& os) {
        uint8_t buffer[8] = {0};

        // byte 0: task type in bits 7-6
        // SimpleTask: 0 << 6 = 0x00, ComplexTask: 1 << 6 = 0x40
        buffer[0] = data->getTaskType() << 6;

        // bytes 1-4: float value packed byte by byte using pointer cast
        float processed_value = data->getProcessedValue();
        uint8_t* float_bytes = (uint8_t*)&processed_value;
        buffer[1] = float_bytes[0];
        buffer[2] = float_bytes[1];
        buffer[3] = float_bytes[2];
        buffer[4] = float_bytes[3];

        // bytes 5-7: lower 24 bits of timestamp spread across 3 bytes
        uint32_t timestamp = (uint32_t)time(0) & TIMESTAMP_LIMIT;
        buffer[5] = (timestamp >> 16);
        buffer[6] = (timestamp >> 8);
        buffer[7] =  timestamp;

        os << "Packet: ";
        for (int i = 0; i < 8; ++i) {
            os << "0x" << std::setw(2) << std::setfill('0') << std::hex << (int)buffer[i] << " ";
        }
        os << std::dec << std::endl;
    }
};

int main() {
    std::cout << "Starting the data generation pipeline" << std::endl;

    std::atomic<bool> shutdown_flag{false};

    ThreadSafeQueue<std::unique_ptr<ITask> > task_queue;
    ThreadSafeQueue<std::unique_ptr<ITask> > processed_queue;

    TaskGenerator generator(task_queue, shutdown_flag);
    TaskProcessor processor(task_queue, processed_queue, shutdown_flag);
    PacketTransmitter transmitter(processed_queue, shutdown_flag);

    std::thread generator_thread(&TaskGenerator::run, &generator);
    std::thread processor_thread(&TaskProcessor::run, &processor);
    std::thread transmitter_thread(&PacketTransmitter::run, &transmitter, std::ref(std::cout));

    std::this_thread::sleep_for(std::chrono::seconds(SIMULATION_DURATION));

    shutdown_flag = true;

    generator_thread.join();
    processor_thread.join();
    transmitter_thread.join();

    std::cout << "Data Gen pipeline Finished." << std::endl;

    return 0;
}