#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>

#include <string>

#include "random_market.h"
#include "simple_engine.h"
#include "trigger_engine.h"


// Returns the time that 'percent'% of the measurements do not exceed. The times must be sorted.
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

// Runs every Price change on the Engine, and returns the time of each one in nanoseconds.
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

// Fills an Engine with Instructions, measures it, and prints one line of the table.
template <typename Engine>
void run_benchmark(const std::string& name, int num_instructions, int num_price_changes) {
    RandomMarket market(42);
    Engine engine(market.get_opening_prices());

    for (int i = 0; i < num_instructions; ++i) {
        engine.add_instruction(1, market.conditions());
    }

    // Create all Price changes before the measurement, so that only the Engine is measured.
    std::vector<PriceChange> price_changes;
    for (int i = 0; i < num_price_changes; ++i) {
        price_changes.push_back(market.price_change());
    }

    std::vector<long long> times = measure_price_changes(engine, price_changes);
    std::sort(times.begin(), times.end());

    std::cout << std::left << std::setw(20) << name << std::right
              << std::setw(14) << num_instructions
              << std::setw(12) << percentile(times, 50)
              << std::setw(12) << percentile(times, 99)
              << std::setw(12) << percentile(times, 99.9)
              << std::setw(12) << times.back() << "\n";
}


void print_header(const std::string& title) {
    std::cout << "\n" << title << "\n";
    std::cout << std::left << std::setw(20) << "Engine" << std::right
              << std::setw(14) << "Instructions"
              << std::setw(12) << "p50"
              << std::setw(12) << "p99"
              << std::setw(12) << "p99.9"
              << std::setw(12) << "Slowest" << "\n";
}


int main() {
    print_header("Both Engines, the same 1,000 Price changes (Nanoseconds per Price change)");
    for (int num_instructions : {1'000, 10'000, 100'000, 1'000'000}) {
        run_benchmark<SimpleEngine>("SimpleEngine", num_instructions, 1'000);
        run_benchmark<TriggerEngine>("TriggerEngine", num_instructions, 1'000);
        std::cout << "\n";
    }

    print_header("TriggerEngine only, 1,000,000 Price changes (Nanoseconds per Price change)");
    for (int num_instructions : {1'000, 10'000, 100'000, 1'000'000}) {
        run_benchmark<TriggerEngine>("TriggerEngine", num_instructions, 1'000'000);
    }
}
