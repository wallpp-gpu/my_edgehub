#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <optional>

namespace ocpp{

using Json = nlohmann::json;

enum class MessageType {
    Call = 2, 
    CallResult = 3,
    CallError = 4
};

struct OcppMessage {
    MessageType type{MessageType::Call};

    std::string uniqueId;

    std::string action;

    Json payload = Json::object();

    std::string errorCode;

    std::string errorDescription;

    Json errorDetails = Json::object();
};

std::string encodeCall(
    const std::string& uniqueId,
    const std::string& action,
    const Json& payload
);

std::string encodeCallResult(
    const std::string& uniqueId,
    const Json& payload
);

std::string encodeCallError(
    const std::string& uniqueId,
    const std::string& errorCode,
    const std::string& description,
    const Json& details
);

std::optional<OcppMessage> decodeMessage(
    const std::string& text
);

}// namespace ocpp