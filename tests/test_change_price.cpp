#include "trigger_engine.h"

#include <gtest/gtest.h>


// Stock IDs and their Opening Prices in Paise.
const int RELIANCE = 0;
const int NIFTY = 1;
const std::vector<int> OPENING_PRICES = {150000, 2420000};

const int MEERA = 7;
const int ASHA = 8;

const bool AT_OR_BELOW = true;
const bool AT_OR_ABOVE = false;


// Changes a Price and asserts that exactly the expected Instructions are triggered, in this order.
void expect_triggered_by(TriggerEngine &engine, int stock_id, int new_price, const std::vector<int> &expected_ids)
{
    std::vector<int> triggered_ids;

    for (const Instruction_Triggered& triggered : engine.change_price(stock_id, new_price)) {
        Instruction instruction = engine.get_instruction(triggered.instruction_id);

        EXPECT_EQ(triggered.user_id, instruction.user_id);
        EXPECT_EQ(instruction.status, Status::Triggered);
        EXPECT_FALSE(instruction.waiting_condition.has_value());

        triggered_ids.push_back(triggered.instruction_id);
    }

    EXPECT_EQ(triggered_ids, expected_ids);
}

// Asserts that an Instruction still waits, and that it waits on the expected Condition.
void expect_still_waiting_on(const TriggerEngine &engine, int instruction_id, int expected_condition)
{
    Instruction instruction = engine.get_instruction(instruction_id);

    EXPECT_EQ(instruction.status, Status::Waiting);
    EXPECT_EQ(instruction.waiting_condition, expected_condition);
}


TEST(ChangePrice, TriggersWhenThePriceRisesToTheLevel)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    expect_triggered_by(engine, RELIANCE, 151999, {});
    expect_triggered_by(engine, RELIANCE, 152000, {0});
}

TEST(ChangePrice, TriggersWhenThePriceFallsToTheLevel)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});

    expect_triggered_by(engine, RELIANCE, 148001, {});
    expect_triggered_by(engine, RELIANCE, 148000, {0});
}

TEST(ChangePrice, TriggersWhenThePriceJumpsPastTheLevel)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{NIFTY, 2400000, AT_OR_BELOW}});

    expect_triggered_by(engine, RELIANCE, 190000, {0});
    expect_triggered_by(engine, NIFTY, 2000000, {1});
}

TEST(ChangePrice, TriggersAnInstructionOnlyOnce)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    expect_triggered_by(engine, RELIANCE, 152500, {0});
    expect_triggered_by(engine, RELIANCE, 150000, {});
    expect_triggered_by(engine, RELIANCE, 152500, {});
}


TEST(ChangePrice, MovesToTheNextFalseCondition)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}, {NIFTY, 2410000, AT_OR_BELOW}});
    expect_still_waiting_on(engine, 0, 0);

    expect_triggered_by(engine, RELIANCE, 152500, {});
    expect_still_waiting_on(engine, 0, 1);

    expect_triggered_by(engine, NIFTY, 2405000, {0});
}

TEST(ChangePrice, MovesToTheFarthestOfTheFalseConditions)
{
    // Four Stocks at 1,500: Their Conditions are 25%, 6.25%, 16.67% and 11.76% away.
    TriggerEngine engine({150000, 150000, 150000, 150000});
    engine.add_instruction(MEERA, {{0, 200000, AT_OR_ABOVE}, {1, 160000, AT_OR_ABOVE}, {2, 180000, AT_OR_ABOVE}, {3, 170000, AT_OR_ABOVE}});
    expect_still_waiting_on(engine, 0, 0);

    // The first Condition is now true, so the third one is the farthest false Condition.
    expect_triggered_by(engine, 0, 200000, {});
    expect_still_waiting_on(engine, 0, 2);
}

TEST(ChangePrice, GoesBackToAConditionThatBecameFalseAgain)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}, {NIFTY, 2410000, AT_OR_BELOW}});

    expect_triggered_by(engine, RELIANCE, 152500, {});
    expect_triggered_by(engine, RELIANCE, 151000, {});
    expect_still_waiting_on(engine, 0, 1);

    expect_triggered_by(engine, NIFTY, 2405000, {});
    expect_still_waiting_on(engine, 0, 0);

    expect_triggered_by(engine, RELIANCE, 152000, {0});
}

TEST(ChangePrice, WaitsForThePriceToComeBackIntoARange)
{
    // Reliance between 1,600 and 1,700.
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 160000, AT_OR_ABOVE}, {RELIANCE, 170000, AT_OR_BELOW}});
    expect_still_waiting_on(engine, 0, 0);

    expect_triggered_by(engine, RELIANCE, 180000, {});
    expect_still_waiting_on(engine, 0, 1);

    expect_triggered_by(engine, RELIANCE, 165000, {0});
}


TEST(ChangePrice, TriggersManyInstructionsInTheOrderOfTheirIds)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 153000, AT_OR_ABOVE}});
    engine.add_instruction(ASHA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(ASHA, {{RELIANCE, 156000, AT_OR_ABOVE}});

    expect_triggered_by(engine, RELIANCE, 154000, {0, 1, 2});
    expect_still_waiting_on(engine, 3, 0);
    expect_triggered_by(engine, RELIANCE, 156000, {3});
}

TEST(ChangePrice, TriggersManyFallingInstructionsInTheOrderOfTheirIds)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});
    engine.add_instruction(ASHA, {{RELIANCE, 147000, AT_OR_BELOW}});
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});
    engine.add_instruction(ASHA, {{RELIANCE, 144000, AT_OR_BELOW}});

    expect_triggered_by(engine, RELIANCE, 146000, {0, 1, 2});
    expect_still_waiting_on(engine, 3, 0);
    expect_triggered_by(engine, RELIANCE, 144000, {3});
}

TEST(ChangePrice, TriggersOneInstructionAndMovesAnother)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}, {NIFTY, 2410000, AT_OR_BELOW}});
    engine.add_instruction(ASHA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    expect_triggered_by(engine, RELIANCE, 152000, {1});
    expect_still_waiting_on(engine, 0, 1);
}


TEST(ChangePrice, ANewInstructionSeesTheLatestPrice)
{
    TriggerEngine engine(OPENING_PRICES);
    expect_triggered_by(engine, RELIANCE, 152500, {});

    Reply reply = engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    EXPECT_TRUE(std::holds_alternative<Instruction_Triggered>(reply));
}

TEST(ChangePrice, RejectsABadPriceChangeAndKeepsTheOldPrice)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});

    EXPECT_THROW(engine.change_price(-1, 150000), std::invalid_argument);
    EXPECT_THROW(engine.change_price(2, 150000), std::invalid_argument);
    EXPECT_THROW(engine.change_price(RELIANCE, 0), std::invalid_argument);
    EXPECT_THROW(engine.change_price(RELIANCE, -1), std::invalid_argument);

    expect_still_waiting_on(engine, 0, 0);

    // Reliance is still at 1,500, so this Condition is false.
    Reply reply = engine.add_instruction(MEERA, {{RELIANCE, 149000, AT_OR_BELOW}});
    EXPECT_TRUE(std::holds_alternative<Instruction_Accepted>(reply));
}
