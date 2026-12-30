#include "replies.h"


Bytes
encode_reply(const Reply& reply) {
    ByteWriter writer;

    if (std::holds_alternative<Instruction_Accepted>(reply)) {
        writer.write_byte(static_cast<std::uint8_t>(ReplyType::InstructionAccepted));

        const int userID = std::get<Instruction_Accepted>(reply).user_id;
        const int instructionID = std::get<Instruction_Accepted>(reply).instruction_id;

        writer.write_int(userID);
        writer.write_int(instructionID);
    }
    else if (std::holds_alternative<Instruction_Triggered>(reply)) {
        writer.write_byte(static_cast<std::uint8_t>(ReplyType::InstructionTriggered));

        const int userID = std::get<Instruction_Triggered>(reply).user_id;
        const int instructionID = std::get<Instruction_Triggered>(reply).instruction_id;

        writer.write_int(userID);
        writer.write_int(instructionID);
    }
    else if (std::holds_alternative<Instruction_Rejected>(reply)) {
        writer.write_byte(static_cast<std::uint8_t>(ReplyType::InstructionRejected));

        const int userID = std::get<Instruction_Rejected>(reply).user_id;
        const std::uint8_t rejectionReason = static_cast<std::uint8_t>(std::get<Instruction_Rejected>(reply).reason);

        writer.write_int(userID);
        writer.write_byte(rejectionReason);
    }
    else if (std::holds_alternative<Cancellation_Successful>(reply)) {
        writer.write_byte(static_cast<std::uint8_t>(ReplyType::CancellationSuccessful));

        const int userID = std::get<Cancellation_Successful>(reply).user_id;
        const int instructionID = std::get<Cancellation_Successful>(reply).instruction_id;

        writer.write_int(userID);
        writer.write_int(instructionID);
    }
    else if (std::holds_alternative<Cancellation_Refused>(reply)) {
        writer.write_byte(static_cast<std::uint8_t>(ReplyType::CancellationRefused));

        const int userID = std::get<Cancellation_Refused>(reply).user_id;
        const int instructionID = std::get<Cancellation_Refused>(reply).instruction_id;
        const std::uint8_t cancelRefusalReason = static_cast<std::uint8_t>(std::get<Cancellation_Refused>(reply).reason);

        writer.write_int(userID);
        writer.write_int(instructionID);
        writer.write_byte(cancelRefusalReason);
    }

    return writer.get_bytes();
}

std::optional<Reply>
decode_reply(std::span<const std::uint8_t> bytes) {
    ByteReader reader(bytes);

    std::uint8_t task = reader.read_byte();
    if (reader.has_failed()) return std::nullopt;       // Handles the case when bytes.size() == 0.

    if (task == static_cast<std::uint8_t>(ReplyType::InstructionAccepted)) {
        const int userID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const int instructionID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        // The 'position' value in the 'reader' object should be at 'index = bytes.size()', because this ReplyType(InstructionAccepted) has been parsed from start-to-end.
        // And if position < bytes.size(), it means that there are extra bytes at the end which serve no purpose and could be dangerous.
        if (!reader.is_at_end()) return std::nullopt;

        Instruction_Accepted accepted_reply{};
        accepted_reply.user_id = userID;
        accepted_reply.instruction_id = instructionID;

        return accepted_reply;
    }
    else if (task == static_cast<std::uint8_t>(ReplyType::InstructionTriggered)) {
        const int userID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const int instructionID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        if (!reader.is_at_end()) return std::nullopt;

        Instruction_Triggered triggered_reply{};
        triggered_reply.user_id = userID;
        triggered_reply.instruction_id = instructionID;

        return triggered_reply;
    }
    else if (task == static_cast<std::uint8_t>(ReplyType::InstructionRejected)) {
        const int userID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const std::uint8_t rejectionReason = reader.read_byte();
        if (reader.has_failed() || rejectionReason > static_cast<std::uint8_t>(RejectionReason::ConflictingConditions)) {
            return std::nullopt;
        }

        if (!reader.is_at_end()) return std::nullopt;

        Instruction_Rejected rejected_reply{};
        rejected_reply.user_id = userID;
        rejected_reply.reason = static_cast<RejectionReason>(rejectionReason);

        return rejected_reply;
    }
    else if (task == static_cast<std::uint8_t>(ReplyType::CancellationSuccessful)) {
        const int userID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const int instructionID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        if (!reader.is_at_end()) return std::nullopt;

        Cancellation_Successful successfulCancellation_reply{};
        successfulCancellation_reply.user_id = userID;
        successfulCancellation_reply.instruction_id = instructionID;

        return successfulCancellation_reply;
    }
    else if (task == static_cast<std::uint8_t>(ReplyType::CancellationRefused)) {
        const int userID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const int instructionID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const std::uint8_t cancelRefusalReason = reader.read_byte();
        if (reader.has_failed() || cancelRefusalReason > static_cast<std::uint8_t>(CancelRefusalReason::AlreadyCancelled)) {
            return std::nullopt;
        }

        if (!reader.is_at_end()) return std::nullopt;

        Cancellation_Refused refusedCancellation_reply{};
        refusedCancellation_reply.user_id = userID;
        refusedCancellation_reply.instruction_id = instructionID;
        refusedCancellation_reply.reason = static_cast<CancelRefusalReason>(cancelRefusalReason);

        return refusedCancellation_reply;
    }

    return std::nullopt;
}
