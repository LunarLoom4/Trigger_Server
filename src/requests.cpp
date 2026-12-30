#include <stdexcept>

#include <string>

#include "requests.h"


Bytes
encode_request(const Request& request) {
    ByteWriter writer;

    if (std::holds_alternative<Request_LogIn>(request)) {
        writer.write_byte(static_cast<std::uint8_t>(RequestType::LogIn));

        const int userID = std::get<Request_LogIn>(request).user_id;
        writer.write_int(userID);
    }
    else if (std::holds_alternative<Request_AddInstruction>(request)) {
        writer.write_byte(static_cast<std::uint8_t>(RequestType::AddInstruction));

        const std::vector<Condition> conditions = std::get<Request_AddInstruction>(request).conditions;
        if (conditions.size() > MAX_CONDITIONS) {
            throw std::invalid_argument("A maximum of " + std::to_string(MAX_CONDITIONS) + " Conditions are allowed in an Instruction.");
        }

        writer.write_byte(static_cast<std::uint8_t>(conditions.size()));

        for (const Condition& condition : conditions) {
            writer.write_int(condition.stock_id);
            writer.write_int(condition.price_level);
            writer.write_byte(static_cast<uint8_t>(condition.is_below));
        }
    }
    else if (std::holds_alternative<Request_CancelInstruction>(request)) {
        writer.write_byte(static_cast<std::uint8_t>(RequestType::CancelInstruction));

        const int instructionID = std::get<Request_CancelInstruction>(request).instruction_id;
        writer.write_int(instructionID);
    }
    else if (std::holds_alternative<Request_ChangePrice>(request)) {
        writer.write_byte(static_cast<std::uint8_t>(RequestType::ChangePrice));

        const int stockID = std::get<Request_ChangePrice>(request).stock_id;
        const int newPrice = std::get<Request_ChangePrice>(request).new_price;

        writer.write_int(stockID);
        writer.write_int(newPrice);
    }

    return writer.get_bytes();
}

std::optional<Request>
decode_request(std::span<const std::uint8_t> bytes) {
    ByteReader reader(bytes);

    std::uint8_t task = reader.read_byte();
    if (reader.has_failed()) return std::nullopt;       // Handles the case when bytes.size() == 0.

    if (task == static_cast<std::uint8_t>(RequestType::LogIn)) {
        const int userID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        // The 'position' value in the 'reader' object should be at 'index = bytes.size()', because this RequestType(LogIn) has already been parsed from start-to-end.
        // And if position < bytes.size(), it means that there are extra bytes at the end which serve no purpose and could be dangerous.
        if (!reader.is_at_end()) return std::nullopt;

        Request_LogIn login_req{};
        login_req.user_id = userID;

        return login_req;
    }
    else if (task == static_cast<std::uint8_t>(RequestType::AddInstruction)) {
        const std::uint8_t numConditions = reader.read_byte();
        if (reader.has_failed()) return std::nullopt;

        Request_AddInstruction addInstruction_req{};
        addInstruction_req.conditions = {};

        for (int condition_no = 1; condition_no <= numConditions; ++condition_no) {
            const int stockID = reader.read_int();
            if (reader.has_failed()) return std::nullopt;

            const int priceLevel = reader.read_int();
            if (reader.has_failed()) return std::nullopt;

            const std::uint8_t isBelow = reader.read_byte();
            if (reader.has_failed() || isBelow > 1) return std::nullopt;

            addInstruction_req.conditions.push_back(Condition{stockID, priceLevel, static_cast<bool>(isBelow)});
        }

        if (!reader.is_at_end()) return std::nullopt;

        return addInstruction_req;
    }
    else if (task == static_cast<std::uint8_t>(RequestType::CancelInstruction)) {
        const int instructionID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        if (!reader.is_at_end()) return std::nullopt;

        Request_CancelInstruction cancelInstruction_req{};
        cancelInstruction_req.instruction_id = instructionID;

        return cancelInstruction_req;
    }
    else if (task == static_cast<std::uint8_t>(RequestType::ChangePrice)) {
        const int stockID = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        const int newPrice = reader.read_int();
        if (reader.has_failed()) return std::nullopt;

        if (!reader.is_at_end()) return std::nullopt;

        Request_ChangePrice changePrice_req{};
        changePrice_req.stock_id = stockID;
        changePrice_req.new_price = newPrice;

        return changePrice_req;
    }

    return std::nullopt;
}
