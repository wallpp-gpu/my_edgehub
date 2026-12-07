#include "ocpp/OcppMessage.h"

namespace ocpp{

std::string encodeCall(
    const std::string& uniqueId,
    const std::string& action,
    const Json& payload){
        return Json::array({static_cast<int>(MessageType::Call), uniqueId, action, payload}).dump();
}

std::string encodeCallResult(const std::string& uniqueId, const Json& payload){
    return Json::array({static_cast<int>(MessageType::CallResult), uniqueId, payload}).dump();
}

std::string encodeCallError(
    const std::string& uniqueId,
    const std::string& errorCode,
    const std::string& description,
    const Json& details)
{
    return Json::array({
        static_cast<int>(MessageType::CallError),
        uniqueId,
        errorCode,
        description,
        details
    }).dump();
}

std::optional<OcppMessage> decodeMessage(const std::string& text){
    try{
        Json data = Json::parse(text);

        if(!data.is_array() || data.size() < 2){
            return std::nullopt;
        }

        if(!data[0].is_number_integer() || !data[1].is_string()){
            return std::nullopt;
        }

        OcppMessage message;

        int type = data[0].get<int>();

        message.uniqueId = data[1].get<std::string>();

        if(message.uniqueId.empty() || message.uniqueId.size() > 36){
            return std::nullopt;
        }

        switch (type){
            case 2:
                if(data.size() != 4 || !data[2].is_string() || !data[3].is_object()){
                    return std::nullopt;
                }
                message.type = MessageType::Call;

                message.action =
                    data[2].get<std::string>();

                message.payload = data[3];

                break;

            case 3:

                if (data.size() != 3 ||
                    !data[2].is_object()) {
                    return std::nullopt;
                }

                message.type =
                    MessageType::CallResult;

                message.payload = data[2];

                break;

            case 4:

                if (data.size() != 5 ||
                    !data[2].is_string() ||
                    !data[3].is_string() ||
                    !data[4].is_object()) {
                    return std::nullopt;
                }

                message.type =
                    MessageType::CallError;

                message.errorCode =
                    data[2].get<std::string>();

                message.errorDescription =
                    data[3].get<std::string>();

                message.errorDetails = data[4];

                break;

            default:
                return std::nullopt;
        }

        return message;
    }catch(const Json::exception&){
        return std::nullopt;
    }
}

}