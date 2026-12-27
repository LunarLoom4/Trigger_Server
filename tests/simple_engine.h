#pragma once

#include <stdexcept>

#include "types.h"


// A slow Engine that is so simple that its answers are easy to trust.
// It has NO Waiting Lists: After every Price change, it checks every Instruction.
class SimpleEngine {
public:
    explicit SimpleEngine(const std::vector<int>& opening_prices) : prices(opening_prices) {}

    Reply add_instruction(int user_id, const std::vector<Condition>& conditions) {
        std::optional<RejectionReason> problem = find_problem(conditions);
        if (problem != std::nullopt) {
            return Instruction_Rejected{user_id, *problem};
        }

        Instruction instruction;
        instruction.id = static_cast<int>(instructions.size());
        instruction.user_id = user_id;
        instruction.conditions = conditions;

        if (are_all_true(conditions)) {
            instruction.status = Status::Triggered;
            instructions.push_back(instruction);
            return Instruction_Triggered{user_id, instruction.id};
        }

        instruction.status = Status::Waiting;
        instructions.push_back(instruction);

        return Instruction_Accepted{user_id, instruction.id};
    }

    // Throws std::invalid_argument if the Stock is unknown, or if the new Price is zero or negative.
    std::vector<Instruction_Triggered> change_price(int stock_id, int new_price) {
        if (!is_known_stock(stock_id)) {
            throw std::invalid_argument("The Stock is unknown");
        }

        if (new_price <= 0) {
            throw std::invalid_argument("The New Price for a Stock must be positive.");
        }

        prices[stock_id] = new_price;

        std::vector<Instruction_Triggered> triggered_instructions{};
        for (Instruction& instruction : instructions) {
            if (instruction.status == Status::Waiting && are_all_true(instruction.conditions)) {
                instruction.status = Status::Triggered;
                triggered_instructions.push_back(Instruction_Triggered{instruction.user_id, instruction.id});
            }
        }

        return triggered_instructions;
    }

    Reply cancel_instruction(int user_id, int instruction_id) {
        // Search for an Instruction with this ID that belongs to this User.
        for (Instruction& instruction : instructions) {
            if (instruction.id != instruction_id || instruction.user_id != user_id) {
                continue;
            }

            if (instruction.status == Status::Triggered) {
                return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::AlreadyTriggered};
            }

            if (instruction.status == Status::Cancelled) {
                return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::AlreadyCancelled};
            }

            instruction.status = Status::Cancelled;
            return Cancellation_Successful{user_id, instruction_id};
        }

        return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::NonExistingInstruction};
    }

    Instruction get_instruction(int instruction_id) const {
        return instructions[instruction_id];
    }

    int num_instructions() const {
        return static_cast<int>(instructions.size());
    }

private:
    std::vector<int> prices;                    // Position = Stock ID.
    std::vector<Instruction> instructions;      // Position = Instruction ID.

    bool is_known_stock(int stock_id) const {
        return stock_id >= 0 && stock_id < static_cast<int>(prices.size());
    }

    // Returns true if every Condition is true at the latest Prices.
    bool are_all_true(const std::vector<Condition>& conditions) const {
        for (const Condition& condition : conditions) {
            if (condition.is_below) {
                if (prices[condition.stock_id] > condition.price_level) return false;
            }
            else {
                if (prices[condition.stock_id] < condition.price_level) return false;
            }
        }
        return true;
    }

    // Returns the first problem, or no value if the Conditions are valid.
    std::optional<RejectionReason> find_problem(const std::vector<Condition>& conditions) const {
        if (conditions.size() == 0) {
            return RejectionReason::NoConditions;
        }

        for (const Condition& condition : conditions) {
            // Out-of-bounds Stock ID.
            if (condition.stock_id < 0 || condition.stock_id >= static_cast<int>(prices.size())) {
                return RejectionReason::UnknownStock;
            }

            // Unrealistic Price Level.
            if (condition.price_level <= 0) {
                return RejectionReason::InvalidPriceLevel;
            }
        }

        // Conflicting conditions occur when for the SAME stock, the 'dipping bid's' price level is lower than 'rising bid's' price level.

        // Compare every Condition with every other Condition of the same Stock.
        for (const Condition& above : conditions) {
            for (const Condition& below : conditions) {
                if (above.stock_id != below.stock_id || above.is_below || !below.is_below) {
                    continue;
                }

                if (above.price_level > below.price_level) {
                    return RejectionReason::ConflictingConditions;
                }
            }
        }

        return std::nullopt;
    }
};
