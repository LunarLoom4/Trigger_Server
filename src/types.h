#pragma once

#include <optional>
#include <variant>
#include <utility>
#include <vector>
#include <set>


// Stages in the life of an Instruction.
enum class Status {
    Saved,      // Only stored, not processed yet.
    Waiting,
    Triggered,
    Cancelled
};

// A comparison condition between the Price of a Stock and the Price Level in an Instruction.
struct Condition {
    int stock_id;
    int price_level;    // In 'paise'.
    bool is_below;      // True means 'at or below', false means 'at or above'.
};

// All the conditions of an Instruction must be true for it to be triggered.
struct Instruction {
    int id;
    int user_id;
    std::vector<Condition> conditions;
    std::optional<int> waiting_condition;   // Has a value ONLY when the 'status' is in 'Waiting'.
    Status status = Status::Saved;
};


// Defined per Stock. Stores 'Instruction's that are in 'Waiting'.
// Each entry is {Price Level, Instruction ID}, sorted by Level and then by ID.
struct WaitingLists {
    std::set<std::pair<int, int>> falling_price_levels;
    std::set<std::pair<int, int>> rising_price_levels;
};


// Reasons why an Instruction can be rejected.
enum class RejectionReason {
    NoConditions,
    UnknownStock,
    InvalidPriceLevel,          // The Price level is zero or negative.
    ConflictingConditions       // The Conditions can never be true together.
};

// Return-type when an Instruction is Accepted.
struct Instruction_Accepted {
    int user_id;
    int instruction_id;
};

// Return-type when an accepted Instruction is successful and Triggered.
struct Instruction_Triggered {
    int user_id;
    int instruction_id;
};

// Return-type when an Instruction is Rejected (Bad Instruction).
struct Instruction_Rejected {
    int user_id;
    int instruction_id;
    RejectionReason reason;
};

using Reply = std::variant<Instruction_Accepted, Instruction_Triggered, Instruction_Rejected>;
