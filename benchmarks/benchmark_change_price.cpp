#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>

#include <string>

#include "random_market.h"
#include "simple_engine.h"
#include "trigger_engine.h"


// Returns the time that 'percent'% of the measurements do not exceed. The times must be sorted.
// Example: If percentile(times, 99) returns 500, then 99 of every 100 calls took 500 ns or less.
long long percentile(const std::vector<long long>& sorted_times, double percent) {
    size_t num_of_measurements = sorted_times.size();
    size_t index = num_of_measurements * percent / 100;

    if (index == 0) {
        return sorted_times[0];
    }
    else if (index >= num_of_measurements) {
        return sorted_times[num_of_measurements - 1];
    }

    return sorted_times[index - 1];
}

// Calls 'add_instruction' once for every new Instruction, and returns how many nanoseconds each call took.
template <typename Engine>
std::vector<long long> measure_new_instructions(Engine& engine, const std::vector<std::vector<Condition>>& new_instructions) {
    std::vector<long long> add_instruction_times;
    add_instruction_times.reserve(new_instructions.size());

    for (const std::vector<Condition>& new_instruction : new_instructions) {
        auto start = std::chrono::steady_clock::now();

        engine.add_instruction(1, new_instruction);

        auto end = std::chrono::steady_clock::now();
        long long time = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

        add_instruction_times.push_back(time);
    }
    return add_instruction_times;
}

// Calls 'change_price' once for every Price change, and returns how many nanoseconds each call took.
template <typename Engine>
std::vector<long long> measure_price_changes(Engine& engine, const std::vector<PriceChange>& price_changes) {
    std::vector<long long> price_change_times;
    price_change_times.reserve(price_changes.size());

    for (const PriceChange& price_change : price_changes) {
        auto start = std::chrono::steady_clock::now();

        engine.change_price(price_change.stock_id, price_change.new_price);

        auto end = std::chrono::steady_clock::now();
        long long time = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

        price_change_times.push_back(time);
    }
    return price_change_times;
}

// Sorts the times and prints them as one row of the table.
void print_times(const std::string& name, int num_instructions, std::vector<long long> times) {
    std::sort(times.begin(), times.end());

    std::cout << std::left << std::setw(20) << name << std::right
              << std::setw(14) << num_instructions
              << std::setw(12) << percentile(times, 50)
              << std::setw(12) << percentile(times, 99)
              << std::setw(12) << percentile(times, 99.9)
              << std::setw(12) << times.back() << "\n";
}

// Prints the title and the column names of the table.
void print_header(const std::string& title) {
    std::cout << "\n" << title << "\n";
    std::cout << std::left << std::setw(20) << "Engine" << std::right
              << std::setw(14) << "Instructions"
              << std::setw(12) << "p50"
              << std::setw(12) << "p99"
              << std::setw(12) << "p99.9"
              << std::setw(12) << "Slowest" << "\n";
}


// Measures how long an Engine takes to add ONE Instruction when it already holds 'num_instructions' of them.
// It adds 10% more Instructions and measures each one, because a single measurement would not be reliable.
template <typename Engine>
void run_new_instructions_benchmark(const std::string& name, int num_instructions) {
    RandomMarket market(42);
    Engine engine(market.get_opening_prices());

    // Fills the Engine. This part is not measured.
    for (int i = 0; i < num_instructions; ++i) {
        engine.add_instruction(1, market.conditions());
    }

    // Creates the new Instructions before the measurement, so that only the Engine is measured.
    std::vector<std::vector<Condition>> new_instructions;
    for (int i = 0; i < num_instructions / 10; ++i) {
        new_instructions.push_back(market.conditions());
    }

    print_times(name, num_instructions, measure_new_instructions(engine, new_instructions));
}

// Measures how long an Engine takes to handle ONE Price change when it holds 'num_instructions' Instructions.
template <typename Engine>
void run_price_change_benchmark(const std::string& name, int num_instructions, int num_price_changes) {
    RandomMarket market(42);
    Engine engine(market.get_opening_prices());

    // Fills the Engine. This part is not measured.
    for (int i = 0; i < num_instructions; ++i) {
        engine.add_instruction(1, market.conditions());
    }

    // Creates the Price changes before the measurement, so that only the Engine is measured.
    std::vector<PriceChange> price_changes;
    for (int i = 0; i < num_price_changes; ++i) {
        price_changes.push_back(market.price_change());
    }

    print_times(name, num_instructions, measure_price_changes(engine, price_changes));
}


int main() {
    // Table 1: How long does it take to add an Instruction?
    print_header("Both Engines, 10% more Instructions (Nanoseconds per New Instruction)");
    for (int num_instructions : {1'000, 10'000, 100'000, 1'000'000}) {
        run_new_instructions_benchmark<SimpleEngine>("SimpleEngine", num_instructions);
        run_new_instructions_benchmark<TriggerEngine>("TriggerEngine", num_instructions);
        std::cout << "\n";
    }

    std::cout << "-----------------------------------------------------------------------------------" << "\n";

    // Table 2: How long does it take to process a Price Change?
    print_header("Both Engines, the same 1,000 Price changes (Nanoseconds per Price change)");
    for (int num_instructions : {1'000, 10'000, 100'000, 1'000'000}) {
        run_price_change_benchmark<SimpleEngine>("SimpleEngine", num_instructions, 1'000);
        run_price_change_benchmark<TriggerEngine>("TriggerEngine", num_instructions, 1'000);
        std::cout << "\n";
    }

    std::cout << "-----------------------------------------------------------------------------------" << "\n";

    // Table 3: How fast is the TriggerEngine over many Price changes? More measurements makes p99 and p99.9 reliable.
    print_header("TriggerEngine only, 1,000,000 Price changes (Nanoseconds per Price change)");
    for (int num_instructions : {1'000, 10'000, 100'000, 1'000'000}) {
        run_price_change_benchmark<TriggerEngine>("TriggerEngine", num_instructions, 1'000'000);
        std::cout << "\n";
    }

    std::cout << "-----------------------------------------------------------------------------------" << "\n";
}
