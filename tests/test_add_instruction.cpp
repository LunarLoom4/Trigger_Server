#include "trigger_engine.h"

#include <gtest/gtest.h>


// Stock IDs and their Opening Prices in Paise.
const int RELIANCE = 0;
const int NIFTY = 1;
const std::vector<int> OPENING_PRICES = {150000, 2420000};

const int MEERA = 7;

const bool AT_OR_BELOW = true;
const bool AT_OR_ABOVE = false;


// Asserts that the Reply is a rejection with the expected reason.
void expect_rejected(const std::vector<Condition> &conditions, RejectionReason expected_reason)
{
    TriggerEngine engine(OPENING_PRICES);

    Reply reply = engine.add_instruction(MEERA, conditions);

    ASSERT_TRUE(std::holds_alternative<Instruction_Rejected>(reply));
    EXPECT_EQ(std::get<Instruction_Rejected>(reply).user_id, MEERA);
    EXPECT_EQ(std::get<Instruction_Rejected>(reply).reason, expected_reason);
}

// Asserts that the Instruction is accepted and waits on the expected Condition.
void expect_waiting_on(const std::vector<Condition> &conditions, int expected_condition)
{
    TriggerEngine engine(OPENING_PRICES);

    Reply reply = engine.add_instruction(MEERA, conditions);

    ASSERT_TRUE(std::holds_alternative<Instruction_Accepted>(reply));
    EXPECT_EQ(std::get<Instruction_Accepted>(reply).user_id, MEERA);

    Instruction instruction = engine.get_instruction(std::get<Instruction_Accepted>(reply).instruction_id);

    EXPECT_EQ(instruction.user_id, MEERA);
    EXPECT_EQ(instruction.conditions.size(), conditions.size());
    EXPECT_EQ(instruction.status, Status::Waiting);
    EXPECT_EQ(instruction.waiting_condition, expected_condition);
}

// Asserts that the Instruction is triggered as soon as it arrives.
void expect_triggered(const std::vector<Condition> &conditions)
{
    TriggerEngine engine(OPENING_PRICES);

    Reply reply = engine.add_instruction(MEERA, conditions);

    ASSERT_TRUE(std::holds_alternative<Instruction_Triggered>(reply));
    EXPECT_EQ(std::get<Instruction_Triggered>(reply).user_id, MEERA);

    Instruction instruction = engine.get_instruction(std::get<Instruction_Triggered>(reply).instruction_id);

    EXPECT_EQ(instruction.status, Status::Triggered);
    EXPECT_FALSE(instruction.waiting_condition.has_value());
}


TEST(AddInstruction, WaitsOnTheFarthestFalseConditionInPercent)
{
    // Reliance is 1.32% away and Nifty is 1.26% away, although Nifty is farther in rupees.
    Condition reliance = {RELIANCE, 152000, AT_OR_ABOVE};
    Condition nifty = {NIFTY, 2390000, AT_OR_BELOW};

    expect_waiting_on({reliance, nifty}, 0);
    expect_waiting_on({nifty, reliance}, 1);
}

TEST(AddInstruction, WaitsOnAFallingConditionWhenItIsTheFarthest)
{
    // Reliance is 7.14% away and Nifty is 0.41% away.
    Condition reliance = {RELIANCE, 140000, AT_OR_BELOW};
    Condition nifty = {NIFTY, 2430000, AT_OR_ABOVE};

    expect_waiting_on({reliance, nifty}, 0);
    expect_waiting_on({nifty, reliance}, 1);
}

TEST(AddInstruction, MeasuresThePercentageFromThePriceLevel)
{
    // Reliance is 50% of its Price Level away and Nifty is 142% of its Price Level away.
    Condition reliance = {RELIANCE, 300000, AT_OR_ABOVE};
    Condition nifty = {NIFTY, 1000000, AT_OR_BELOW};

    expect_waiting_on({reliance, nifty}, 1);
    expect_waiting_on({nifty, reliance}, 0);
}

TEST(AddInstruction, NeverWaitsOnATrueCondition)
{
    // The Reliance Condition is true and far from its Level.
    Condition reliance = {RELIANCE, 100000, AT_OR_ABOVE};
    Condition nifty = {NIFTY, 2410000, AT_OR_BELOW};

    expect_waiting_on({reliance, nifty}, 1);
    expect_waiting_on({nifty, reliance}, 0);
}

TEST(AddInstruction, TriggersAtOnceWhenAllConditionsAreTrue)
{
    expect_triggered({{RELIANCE, 140000, AT_OR_ABOVE}});
    expect_triggered({{RELIANCE, 140000, AT_OR_ABOVE}, {NIFTY, 2430000, AT_OR_BELOW}});
}

TEST(AddInstruction, APriceEqualToTheLevelIsTrue)
{
    expect_triggered({{RELIANCE, 150000, AT_OR_ABOVE}});
    expect_triggered({{RELIANCE, 150000, AT_OR_BELOW}});
}

TEST(AddInstruction, OnePaisaAwayFromTheLevelIsFalse)
{
    expect_waiting_on({{RELIANCE, 150001, AT_OR_ABOVE}}, 0);
    expect_waiting_on({{RELIANCE, 149999, AT_OR_BELOW}}, 0);
}

TEST(AddInstruction, RejectsAnInstructionWithoutConditions)
{
    expect_rejected({}, RejectionReason::NoConditions);
}

TEST(AddInstruction, RejectsAnUnknownStock)
{
    Condition good_condition = {RELIANCE, 152000, AT_OR_ABOVE};

    expect_rejected({good_condition, {-1, 152000, AT_OR_ABOVE}}, RejectionReason::UnknownStock);
    expect_rejected({good_condition, {2, 152000, AT_OR_ABOVE}}, RejectionReason::UnknownStock);
}

TEST(AddInstruction, RejectsALevelThatIsNotPositive)
{
    expect_rejected({{RELIANCE, 0, AT_OR_BELOW}}, RejectionReason::InvalidPriceLevel);
    expect_rejected({{RELIANCE, -1, AT_OR_BELOW}}, RejectionReason::InvalidPriceLevel);
}

TEST(AddInstruction, RejectsConditionsThatCanNeverBeTrueTogether)
{
    Condition at_or_above_1600 = {RELIANCE, 160000, AT_OR_ABOVE};
    Condition at_or_below_1400 = {RELIANCE, 140000, AT_OR_BELOW};

    expect_rejected({at_or_above_1600, at_or_below_1400}, RejectionReason::ConflictingConditions);
    expect_rejected({at_or_below_1400, at_or_above_1600}, RejectionReason::ConflictingConditions);
}

TEST(AddInstruction, FindsAConflictAmongManyConditionsOnOneStock)
{
    Condition at_or_below_1400 = {RELIANCE, 140000, AT_OR_BELOW};
    Condition at_or_below_1600 = {RELIANCE, 160000, AT_OR_BELOW};
    Condition at_or_above_1500 = {RELIANCE, 150000, AT_OR_ABOVE};

    expect_rejected({at_or_below_1400, at_or_below_1600, at_or_above_1500}, RejectionReason::ConflictingConditions);
    expect_rejected({at_or_below_1600, at_or_below_1400, at_or_above_1500}, RejectionReason::ConflictingConditions);
}

TEST(AddInstruction, AcceptsARangeOnOneStock)
{
    // Reliance between 1,600 and 1,700.
    expect_waiting_on({{RELIANCE, 160000, AT_OR_ABOVE}, {RELIANCE, 170000, AT_OR_BELOW}}, 0);

    // Reliance at exactly 1,600.
    expect_waiting_on({{RELIANCE, 160000, AT_OR_ABOVE}, {RELIANCE, 160000, AT_OR_BELOW}}, 0);
}

TEST(AddInstruction, GivesTheNextIdOnlyToASavedInstruction)
{
    TriggerEngine engine(OPENING_PRICES);

    Reply first_reply = engine.add_instruction(MEERA, {{RELIANCE, 152000, AT_OR_ABOVE}});
    engine.add_instruction(MEERA, {});
    Reply second_reply = engine.add_instruction(MEERA, {{RELIANCE, 140000, AT_OR_ABOVE}});

    EXPECT_EQ(std::get<Instruction_Accepted>(first_reply).instruction_id, 0);
    EXPECT_EQ(std::get<Instruction_Triggered>(second_reply).instruction_id, 1);

    EXPECT_EQ(engine.get_instruction(0).id, 0);
    EXPECT_EQ(engine.get_instruction(1).id, 1);
}

TEST(OpeningPrices, MustBePositive)
{
    EXPECT_THROW(TriggerEngine({150000, 0}), std::invalid_argument);
    EXPECT_THROW(TriggerEngine({-1, 2420000}), std::invalid_argument);
}
