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


// Cancels an Instruction and asserts that the cancellation succeeds.
void expect_cancelled(TriggerEngine &engine, int user_id, int instruction_id)
{
    Reply reply = engine.cancel_instruction(user_id, instruction_id);

    ASSERT_TRUE(std::holds_alternative<Cancellation_Successful>(reply));
    EXPECT_EQ(std::get<Cancellation_Successful>(reply).user_id, user_id);
    EXPECT_EQ(std::get<Cancellation_Successful>(reply).instruction_id, instruction_id);

    Instruction instruction = engine.get_instruction(instruction_id);

    EXPECT_EQ(instruction.status, Status::Cancelled);
    EXPECT_FALSE(instruction.waiting_condition.has_value());
}

// Tries to cancel an Instruction and asserts that it is refused with the expected reason.
void expect_refused(TriggerEngine &engine, int user_id, int instruction_id, CancelRefusalReason expected_reason)
{
    Reply reply = engine.cancel_instruction(user_id, instruction_id);

    ASSERT_TRUE(std::holds_alternative<Cancellation_Refused>(reply));
    EXPECT_EQ(std::get<Cancellation_Refused>(reply).user_id, user_id);
    EXPECT_EQ(std::get<Cancellation_Refused>(reply).instruction_id, instruction_id);
    EXPECT_EQ(std::get<Cancellation_Refused>(reply).reason, expected_reason);
}

// Changes a Price and returns the IDs of the Instructions that it triggered.
std::vector<int> ids_triggered_by(TriggerEngine &engine, int stock_id, int new_price)
{
    std::vector<int> triggered_ids;

    for (const Instruction_Triggered &triggered : engine.change_price(stock_id, new_price)) {
        triggered_ids.push_back(triggered.instruction_id);
    }

    return triggered_ids;
}


TEST(CancelInstruction, ACancelledInstructionIsNeverTriggered)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});

    expect_cancelled(engine, MEERA, 0);
    expect_cancelled(engine, MEERA, 1);

    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 160000), std::vector<int>{});
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 140000), std::vector<int>{});
    EXPECT_EQ(engine.get_instruction(0).status, Status::Cancelled);
    EXPECT_EQ(engine.get_instruction(1).status, Status::Cancelled);
}

TEST(CancelInstruction, KeepsTheOtherInstructionsAtTheSameLevel)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(ASHA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});
    engine.add_instruction(MEERA, {{RELIANCE, 148000, AT_OR_BELOW}});
    engine.add_instruction(ASHA, {{RELIANCE, 148000, AT_OR_BELOW}});

    expect_cancelled(engine, MEERA, 1);
    expect_cancelled(engine, MEERA, 4);

    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 152000), (std::vector<int>{0, 2}));
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 148000), (std::vector<int>{3, 5}));
}

TEST(CancelInstruction, CancelsAnInstructionThatMovedToAnotherCondition)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}, {NIFTY, 2410000, AT_OR_BELOW}});

    // The Reliance Level is reached, so the Instruction now waits on Nifty.
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 152000), std::vector<int>{});
    expect_cancelled(engine, MEERA, 0);

    EXPECT_EQ(ids_triggered_by(engine, NIFTY, 2400000), std::vector<int>{});
    EXPECT_EQ(engine.get_instruction(0).status, Status::Cancelled);
}

TEST(CancelInstruction, RemovesTheConditionItWaitsOnEvenIfAnotherIsNowFarther)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{NIFTY, 2600000, AT_OR_ABOVE}, {RELIANCE, 148000, AT_OR_BELOW}});
    EXPECT_EQ(engine.get_instruction(0).waiting_condition, 0);

    // Reliance is now the farthest from its Level, but the Instruction still waits on Nifty.
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 300000), std::vector<int>{});
    expect_cancelled(engine, MEERA, 0);

    EXPECT_EQ(ids_triggered_by(engine, NIFTY, 2600000), std::vector<int>{});
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 148000), std::vector<int>{});
    EXPECT_EQ(engine.get_instruction(0).status, Status::Cancelled);
}


TEST(CancelInstruction, RefusesAnInstructionThatDoesNotExist)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    expect_refused(engine, MEERA, -1, CancelRefusalReason::NonExistingInstruction);
    expect_refused(engine, MEERA, 1, CancelRefusalReason::NonExistingInstruction);
    expect_refused(engine, MEERA, -1000000000, CancelRefusalReason::NonExistingInstruction);
    expect_refused(engine, MEERA, 1000000000, CancelRefusalReason::NonExistingInstruction);
}

TEST(CancelInstruction, RefusesAnotherUserAndKeepsTheInstruction)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    expect_refused(engine, ASHA, 0, CancelRefusalReason::NonExistingInstruction);

    EXPECT_EQ(engine.get_instruction(0).status, Status::Waiting);
    EXPECT_EQ(engine.get_instruction(0).waiting_condition, 0);
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 152000), std::vector<int>{0});
}

TEST(CancelInstruction, RevealsNothingAboutTheInstructionsOfAnotherUser)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 140000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    expect_cancelled(engine, MEERA, 1);

    // Instruction 0 is triggered and Instruction 1 is cancelled, but Asha must not learn that.
    expect_refused(engine, ASHA, 0, CancelRefusalReason::NonExistingInstruction);
    expect_refused(engine, ASHA, 1, CancelRefusalReason::NonExistingInstruction);

    EXPECT_EQ(engine.get_instruction(0).status, Status::Triggered);
    EXPECT_EQ(engine.get_instruction(1).status, Status::Cancelled);
}

TEST(CancelInstruction, RefusesATriggeredInstruction)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 140000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    EXPECT_EQ(ids_triggered_by(engine, RELIANCE, 152000), std::vector<int>{1});

    // Instruction 0 was triggered as it arrived, and Instruction 1 by the Price change.
    expect_refused(engine, MEERA, 0, CancelRefusalReason::AlreadyTriggered);
    expect_refused(engine, MEERA, 1, CancelRefusalReason::AlreadyTriggered);

    EXPECT_EQ(engine.get_instruction(0).status, Status::Triggered);
    EXPECT_EQ(engine.get_instruction(1).status, Status::Triggered);
}

TEST(CancelInstruction, RefusesASecondCancellation)
{
    TriggerEngine engine(OPENING_PRICES);
    engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});

    expect_cancelled(engine, MEERA, 0);
    expect_refused(engine, MEERA, 0, CancelRefusalReason::AlreadyCancelled);

    EXPECT_EQ(engine.get_instruction(0).status, Status::Cancelled);
}
