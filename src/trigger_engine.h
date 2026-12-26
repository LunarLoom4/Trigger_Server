#pragma once

#include "types.h"


// A class to handle incoming User Instructions.
class TriggerEngine {
public:
    // Throws std::invalid_argument if an Opening Price is zero or negative.
    explicit TriggerEngine(const std::vector<int>& opening_prices);

    Reply add_instruction(int user_id, const std::vector<Condition>& conditions);

    Instruction get_instruction(int instruction_id) const;

    Reply cancel_instruction(int user_id, int instruction_id);

    std::vector<Instruction_Triggered> change_price(int stock_id, int new_price);

private:
    std::vector<int> prices;                    // Position = Stock ID.
    std::vector<Instruction> instructions;      // Position = Instruction ID.
    std::vector<WaitingLists> waiting_lists;    // Position = Stock ID.

    std::optional<RejectionReason> find_problem_in_conditions(const std::vector<Condition>& conditions) const;

    bool is_condition_true(const Condition& condition) const;

    // Returns the position of the Condition, or no value if all Conditions are true.
    std::optional<int> find_farthest_false_condition(const std::vector<Condition>& conditions) const;

    void add_to_waiting_list(const Condition& false_condition, int instruction_id);

    bool trigger_or_wait(int instruction_id);

    void remove_from_waiting_list(const Condition& false_condition, int instruction_id);
};
