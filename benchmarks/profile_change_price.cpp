#include <iostream>

#include "random_market.h"
#include "trigger_engine.h"


// Repeats many Price changes, so that 'perf' can see where the Engine spends most of its time.
int main() {
    constexpr int NUM_INSTRUCTIONS = 1'000'000;
    constexpr int NUM_PRICE_CHANGES = 10'000'000;

    RandomMarket market(42);
    TriggerEngine engine(market.get_opening_prices());

    for (int i = 0; i < NUM_INSTRUCTIONS; ++i) {
        engine.add_instruction(1, market.conditions());
    }

    size_t num_triggered_instructions = 0;
    for (int i = 0; i < NUM_PRICE_CHANGES; ++i) {
        PriceChange price_change = market.price_change();
        num_triggered_instructions += engine.change_price(price_change.stock_id, price_change.new_price).size();
    }

    std::cout << "Triggered Instructions: " << num_triggered_instructions << "\n";
    return 0;
}
