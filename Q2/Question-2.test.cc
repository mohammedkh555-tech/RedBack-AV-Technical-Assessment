#include <gtest/gtest.h>
#include <vector>
#include <memory>
#include <sstream>
#include <iomanip>
#include <cstring>

// hide the main() in Question-2.cc so it doesnt conflict with GTest's main
#define main simulation_main
#include "Question-2.cc"
#undef main

// === SimpleTask Tests ===

TEST(SimpleTaskTest, ProcessDoublesValue) {
    SimpleTask task(12.5f);
    task.process();
    EXPECT_FLOAT_EQ(task.getProcessedValue(), 25.0f);
}

TEST(SimpleTaskTest, TaskTypeIsZero) {
    SimpleTask task(10.0f);
    EXPECT_EQ(task.getTaskType(), 0);
}

TEST(SimpleTaskTest, ProcessLargeValue) {
    SimpleTask task(500.0f);
    task.process();
    EXPECT_FLOAT_EQ(task.getProcessedValue(), 1000.0f);
}

// === ComplexTask Tests ===

TEST(ComplexTaskTest, ProcessSumsVector) {
    ComplexTask task({1, 2, 3, 4, 5});
    task.process();
    EXPECT_FLOAT_EQ(task.getProcessedValue(), 15.0f);
}

TEST(ComplexTaskTest, TaskTypeIsOne) {
    ComplexTask task({1, 2, 3});
    EXPECT_EQ(task.getTaskType(), 1);
}

TEST(ComplexTaskTest, ProcessSingleElement) {
    ComplexTask task({42});
    task.process();
    EXPECT_FLOAT_EQ(task.getProcessedValue(), 42.0f);
}

// === Bitpacking Tests ===

TEST(BitpackingTest, SimpleTaskByteZero) {
    std::atomic<bool> shutdown{false};
    ThreadSafeQueue<std::unique_ptr<ITask> > queue;
    PacketTransmitter transmitter(queue, shutdown);

    std::unique_ptr<ITask> task = std::make_unique<SimpleTask>(10.0f);
    task->process();

    std::stringstream output;
    transmitter.transmit(task, output);

    std::string result = output.str();
    EXPECT_NE(result.find("0x00"), std::string::npos);
}

TEST(BitpackingTest, ComplexTaskByteZero) {
    std::atomic<bool> shutdown{false};
    ThreadSafeQueue<std::unique_ptr<ITask> > queue;
    PacketTransmitter transmitter(queue, shutdown);

    std::unique_ptr<ITask> task = std::make_unique<ComplexTask>(std::vector<int>{1, 2, 3});
    task->process();

    std::stringstream output;
    transmitter.transmit(task, output);

    std::string result = output.str();
    EXPECT_NE(result.find("0x40"), std::string::npos);
}

TEST(BitpackingTest, OutputHasEightBytes) {
    std::atomic<bool> shutdown{false};
    ThreadSafeQueue<std::unique_ptr<ITask> > queue;
    PacketTransmitter transmitter(queue, shutdown);

    std::unique_ptr<ITask> task = std::make_unique<SimpleTask>(10.0f);
    task->process();

    std::stringstream output;
    transmitter.transmit(task, output);

    std::string result = output.str();
    int count = 0;
    size_t pos = 0;
    while ((pos = result.find("0x", pos)) != std::string::npos) {
        count++;
        pos += 2;
    }
    EXPECT_EQ(count, 8);
}