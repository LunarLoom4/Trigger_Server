#include <optional>
#include <sstream>

#include <gtest/gtest.h>

#include "random_inputs.h"
#include "simple_engine.h"
#include "trigger_engine.h"


const int NUM_ROUNDS = 1000;
const int OPERATIONS_PER_ROUND = 200;


// Changes a Price, and returns no value if the Engine refuses the change.
template <typename Engine>
std::optional<std::vector<Instruction_Triggered>> try_change_price(Engine &engine, int stock_id, int new_price)
{
    try {
        return engine.change_price(stock_id, new_price);
    }
    catch (const std::invalid_argument &) {
        return std::nullopt;
    }
}

// Returns true if every Instruction has the same Status in both Engines.
bool have_same_statuses(const TriggerEngine &engine, const SimpleEngine &simple_engine)
{
    for (int id = 0; id < simple_engine.num_instructions(); ++id) {
        if (engine.get_instruction(id).status != simple_engine.get_instruction(id).status) {
            return false;
        }
    }
    return true;
}

// Runs one random operation on both Engines, and returns true if their answers are the same.
// Writes the operation to 'history', so that a failure can be read and repeated.
bool run_operation(TriggerEngine &engine, SimpleEngine &simple_engine, RandomInputs &random, std::ostream &history)
{
    int choice = random.number_between(1, 100);

    // 40%: Add an Instruction.
    if (choice <= 40) {
        int user_id = random.user_id();
        std::vector<Condition> conditions = random.conditions();

        history << "User " << user_id << " adds an Instruction:";
        for (const Condition &condition : conditions) {
            history << " [Stock " << condition.stock_id << (condition.is_below ? " <= " : " >= ") << condition.price_level << "]";
        }
        history << "\n";

        return engine.add_instruction(user_id, conditions) == simple_engine.add_instruction(user_id, conditions);
    }

    // 40%: Change a Price.
    if (choice <= 80) {
        int stock_id = random.stock_id();
        int new_price = random.price();

        history << "Stock " << stock_id << " changes to " << new_price << "\n";

        return try_change_price(engine, stock_id, new_price) == try_change_price(simple_engine, stock_id, new_price);
    }

    // 20%: Cancel an Instruction.
    int user_id = random.user_id();
    int instruction_id = random.instruction_id(simple_engine.num_instructions());

    history << "User " << user_id << " cancels Instruction " << instruction_id << "\n";

    return engine.cancel_instruction(user_id, instruction_id) == simple_engine.cancel_instruction(user_id, instruction_id);
}


TEST(RandomOperations, GiveTheSameAnswersAsTheSimpleEngine)
{
    for (int seed = 0; seed < NUM_ROUNDS; ++seed) {
        RandomInputs random(seed);
        std::ostringstream history;

        std::vector<int> opening_prices;
        for (int i = 0; i < NUM_STOCKS; ++i) {
            opening_prices.push_back(random.number_between(1, HIGHEST_PRICE));
            history << "Stock " << i << " opens at " << opening_prices[i] << "\n";
        }

        TriggerEngine engine(opening_prices);
        SimpleEngine simple_engine(opening_prices);

        for (int i = 0; i < OPERATIONS_PER_ROUND; ++i) {
            history << i << ". ";
            bool is_same = run_operation(engine, simple_engine, random, history);

            // Stop at the first difference, and show everything that led to it.
            ASSERT_TRUE(is_same) << "Different answers with Seed " << seed << ":\n" << history.str();
            ASSERT_TRUE(have_same_statuses(engine, simple_engine)) << "Different Statuses with Seed " << seed << ":\n" << history.str();
        }
    }
}
