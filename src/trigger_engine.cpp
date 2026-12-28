#include <stdexcept>
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <iterator>

#include <unordered_map>

#include "trigger_engine.h"


TriggerEngine::TriggerEngine(const std::vector<int>& opening_prices) {
    for (int price : opening_prices) {
        if (price <= 0) {
            throw std::invalid_argument("Every Opening Price must be positive.");
        }
    }

    prices = opening_prices;
    waiting_lists.resize(opening_prices.size());
}

std::optional<RejectionReason>
TriggerEngine::find_problem_in_conditions(const std::vector<Condition>& conditions) const {
    // No conditions.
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

    // Conflicting conditions not possible when there is only one condition.
    if (conditions.size() == 1) return std::nullopt;

    // Stock index to 'true': {Lowest Price Level} and 'false': {Highest Price Level}.
    std::unordered_map<int, std::pair<int, int>> stockToPair;

    for (const Condition& condition : conditions) {
        if (condition.is_below) {
            if (stockToPair.find(condition.stock_id) == stockToPair.end()) {
                stockToPair[condition.stock_id].first = condition.price_level;
                stockToPair[condition.stock_id].second = 0;
            }
            else {
                if (stockToPair[condition.stock_id].first == 0) {
                    stockToPair[condition.stock_id].first = condition.price_level;
                }
                else {
                    stockToPair[condition.stock_id].first = std::min(condition.price_level, stockToPair[condition.stock_id].first);
                }
            }
        }
        else {
            if (stockToPair.find(condition.stock_id) == stockToPair.end()) {
                stockToPair[condition.stock_id].first = 0;
                stockToPair[condition.stock_id].second = condition.price_level;
            }
            else {
                if (stockToPair[condition.stock_id].second == 0) {
                    stockToPair[condition.stock_id].second = condition.price_level;
                }
                else {
                    stockToPair[condition.stock_id].second = std::max(condition.price_level, stockToPair[condition.stock_id].second);
                }
            }
        }
    }

    for (auto& [stock_id, pair] : stockToPair) {
        if (pair.first > 0 && pair.second > 0) {
            if (pair.first < pair.second) {
                return RejectionReason::ConflictingConditions;
            }
        }
    }

    return std::nullopt;
}

bool
TriggerEngine::is_condition_true(const Condition& condition) const {
    if (condition.is_below) {
        if (prices[condition.stock_id] <= condition.price_level) {
            return true;
        }
        return false;
    }
    else {
        if (prices[condition.stock_id] >= condition.price_level) {
            return true;
        }
        return false;
    }
}

std::optional<int>
TriggerEngine::find_farthest_false_condition(const std::vector<Condition>& conditions) const {
    int return_index = -1;
    double max_percentage = -1.0;

    for (int i = 0; i < static_cast<int>(conditions.size()); ++i) {
        const Condition& condition = conditions[i];
        if (!is_condition_true(condition)) {
            double percentage = std::abs(1 - (double)prices[condition.stock_id] / condition.price_level) * 100;
            if (percentage > max_percentage) {
                max_percentage = percentage;
                return_index = i;
            }
        }
    }

    if (return_index == -1 || max_percentage == -1.0) {
        return std::nullopt;
    }

    return return_index;
}

void
TriggerEngine::add_to_waiting_list(const Condition& false_condition, int instruction_id) {
    if (false_condition.is_below) {
        waiting_lists[false_condition.stock_id].waiting_to_fall.insert({false_condition.price_level, instruction_id});
    }
    else {
        waiting_lists[false_condition.stock_id].waiting_to_rise.insert({false_condition.price_level, instruction_id});
    }
}

bool
TriggerEngine::trigger_or_wait(int instruction_id) {
    Instruction& instruction = instructions[instruction_id];

    std::optional<int> false_condition_index = find_farthest_false_condition(instruction.conditions);

    if (false_condition_index == std::nullopt) {
        instruction.waiting_condition = std::nullopt;
        instruction.status = Status::Triggered;
        return true;
    }

    instruction.waiting_condition = false_condition_index;
    instruction.status = Status::Waiting;

    const Condition& false_condition = instruction.conditions[*false_condition_index];
    add_to_waiting_list(false_condition, instruction.id);

    return false;
}

Reply
TriggerEngine::add_instruction(int user_id, const std::vector<Condition>& conditions) {
    Instruction instruction;
    instruction.id = static_cast<int>(instructions.size());
    instruction.user_id = user_id;
    instruction.conditions = conditions;

    std::optional<RejectionReason> problem = find_problem_in_conditions(conditions);
    if (problem != std::nullopt) {
        return Instruction_Rejected{user_id, *problem};
    }

    // Add only valid instructions.
    instructions.push_back(instruction);

    if (trigger_or_wait(instruction.id)) {
        return Instruction_Triggered{user_id, instruction.id};
    }

    return Instruction_Accepted{user_id, instruction.id};
}

Instruction
TriggerEngine::get_instruction(int instruction_id) const {
    return instructions[instruction_id];
}

std::vector<Instruction_Triggered>
TriggerEngine::change_price(int stock_id, int new_price) {
    if (stock_id < 0 || stock_id >= static_cast<int>(prices.size())) {
        throw std::invalid_argument("Stock ID not present in the list.");
    }

    if (new_price <= 0) {
        throw std::invalid_argument("The New Price for a Stock must be positive.");
    }

    int old_price = prices[stock_id];
    prices[stock_id] = new_price;

    std::vector<int> fetched_instruction_IDs{};

    if (new_price > old_price) {
        absl::btree_set<std::pair<int, int>>& set_to_iterate = waiting_lists[stock_id].waiting_to_rise;

        if (set_to_iterate.empty()) return std::vector<Instruction_Triggered>{};

        if (new_price >= set_to_iterate.begin()->first) {
            // First element strictly greater than {K, INT_MAX}.
            auto just_greater_iterator = set_to_iterate.upper_bound({new_price, std::numeric_limits<int>::max()});

            for (auto it = set_to_iterate.begin(); it != just_greater_iterator; ++it) {
                fetched_instruction_IDs.push_back(it->second);
            }

            set_to_iterate.erase(set_to_iterate.begin(), just_greater_iterator);
        }
    }
    else if (new_price < old_price) {
        absl::btree_set<std::pair<int, int>>& set_to_iterate = waiting_lists[stock_id].waiting_to_fall;

        if (set_to_iterate.empty()) return std::vector<Instruction_Triggered>{};

        if (new_price <= std::prev(set_to_iterate.end())->first) {
            // First element greater than or equal to {K, INT_MIN}.
            auto first_equal_or_greater_iterator = set_to_iterate.lower_bound({new_price, std::numeric_limits<int>::min()});

            for (auto it = first_equal_or_greater_iterator; it != set_to_iterate.end(); ++it) {
                fetched_instruction_IDs.push_back(it->second);
            }

            set_to_iterate.erase(first_equal_or_greater_iterator, set_to_iterate.end());
        }
    }

    // Sort the IDs to process older instructions first.
    std::sort(fetched_instruction_IDs.begin(), fetched_instruction_IDs.end());

    std::vector<Instruction_Triggered> triggered_instructions{};
    for (int instruction_id : fetched_instruction_IDs) {
        if (trigger_or_wait(instruction_id)) {
            triggered_instructions.push_back(Instruction_Triggered{instructions[instruction_id].user_id, instruction_id});
        }
    }

    return triggered_instructions;
}

void
TriggerEngine::remove_from_waiting_list(const Condition& false_condition, int instruction_id) {
    if (false_condition.is_below) {
        waiting_lists[false_condition.stock_id].waiting_to_fall.erase({false_condition.price_level, instruction_id});
    }
    else {
        waiting_lists[false_condition.stock_id].waiting_to_rise.erase({false_condition.price_level, instruction_id});
    }
}

Reply
TriggerEngine::cancel_instruction(int user_id, int instruction_id) {
    if (instruction_id < 0 || instruction_id >= static_cast<int>(instructions.size())) {
        return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::NonExistingInstruction};
    }

    Instruction& instruction = instructions[instruction_id];

    if (instruction.user_id != user_id) {
        return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::NonExistingInstruction};
    }

    if (instruction.status == Status::Triggered) {
        return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::AlreadyTriggered};
    }

    if (instruction.status == Status::Cancelled) {
        return Cancellation_Refused{user_id, instruction_id, CancelRefusalReason::AlreadyCancelled};
    }

    if (instruction.waiting_condition.has_value()) {
        const Condition& condition = instruction.conditions[*instruction.waiting_condition];
        remove_from_waiting_list(condition, instruction_id);
    }

    instruction.waiting_condition = std::nullopt;
    instruction.status = Status::Cancelled;

    return Cancellation_Successful{user_id, instruction_id};
}
