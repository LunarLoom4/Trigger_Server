#pragma once

#include <optional>
#include <variant>

#include <vector>

#include "absl/container/btree_set.h"


// Stages in the life of an Instruction.
enum class Status {
    Saved,          // Only stored, not processed yet.
    Waiting,
    Triggered,
    Cancelled
};

// A comparison condition between the Price of a Stock and the Price Level in an Instruction.
struct Condition {
    int stock_id;
    int price_level;        // In 'Paise'.
    bool is_below;          // True means 'at or below', false means 'at or above'.

    bool operator == (const Condition&) const = default;
};

// All the conditions of an Instruction must be true for it to be triggered.
struct Instruction {
    int id;
    int user_id;
    std::vector<Condition> conditions;
    std::optional<int> waiting_condition;       // Has a value ONLY when the 'status' is in 'Waiting'.
    Status status = Status::Saved;
};

// Stored per Stock. Stores 'Instruction's that are in 'Waiting'.
// Each entry is {Price Level, Instruction ID}, sorted by Level and then by ID.
struct WaitingLists {
    // It is a B-tree: One node holds many entries (~20-30) side by side, so a search visits only a few nodes.
    absl::btree_set<std::pair<int, int>> waiting_to_fall;
    absl::btree_set<std::pair<int, int>> waiting_to_rise;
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

    bool operator == (const Instruction_Accepted&) const = default;
};

// Return-type when an accepted Instruction is successful and Triggered.
struct Instruction_Triggered {
    int user_id;
    int instruction_id;

    bool operator == (const Instruction_Triggered&) const = default;
};

// Return-type when an Instruction is Rejected (Bad Instruction).
struct Instruction_Rejected {
    int user_id;
    RejectionReason reason;

    bool operator == (const Instruction_Rejected&) const = default;
};


// Reasons why a Cancellation can be refused.
enum class CancelRefusalReason {
    NonExistingInstruction,         // Instruction does NOT exist, or belongs to another User.
    AlreadyTriggered,
    AlreadyCancelled
};

// Return-type when Cancellation of an Instruction is Successful.
struct Cancellation_Successful {
    int user_id;
    int instruction_id;

    bool operator == (const Cancellation_Successful&) const = default;
};

// Return-type when Cancellation of an Instruction is Refused.
struct Cancellation_Refused {
    int user_id;
    int instruction_id;
    CancelRefusalReason reason;

    bool operator == (const Cancellation_Refused&) const = default;
};


using Reply = std::variant<Instruction_Accepted, Instruction_Triggered, Instruction_Rejected, Cancellation_Successful, Cancellation_Refused>;
