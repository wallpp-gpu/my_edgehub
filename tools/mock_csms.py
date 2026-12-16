import asyncio
import json
import websockets

from datetime import datetime, timezone

next_transaction_id = 1001

transactions = {}

allowed_cards = {
    "CARD001",
    "CARD002"
}

def current_time():

    return datetime.now(timezone.utc).strftime(
        "%Y-%m-%dT%H:%M:%SZ"
    )


async def handler(websocket, path=None):
    
    global next_transaction_id

    print("[CSMS] Charger connected", flush=True)

    try:

        async for text in websocket:

            print("[RX]", text, flush=True)

            try:

                message = json.loads(text)

            except json.JSONDecodeError:

                print("[CSMS] Invalid JSON")

                continue

            if not isinstance(message, list):
                continue

            if len(message) != 4:
                continue

            if message[0] != 2:
                continue

            if not isinstance(message[1], str):
                continue

            if not isinstance(message[2], str):
                continue

            if not isinstance(message[3], dict):
                continue

            _, unique_id, action, payload = message

            if action == "BootNotification":

                response = [
                    3,
                    unique_id,
                    {
                        "status": "Accepted",
                        "currentTime": current_time(),
                        "interval": 10
                    }
                ]

            elif action == "Heartbeat":

                response = [
                    3,
                    unique_id,
                    {
                        "currentTime": current_time()
                    }
                ]

            elif action == "StatusNotification":
                
                print(
                    "[CSMS] Connector:",
                    payload.get("connectorId"),
                    "Status:",
                    payload.get("status"),
                    flush=True
                )

                response = [
                    3,
                    unique_id,
                    {}
                ]

            elif action == "TestTimeout":

                # 教学测试：故意不返回响应
                print("[CSMS] Ignoring request")

                continue
            
            elif action == "Authorize":

                id_tag = payload.get("idTag")

                status = (
                    "Accepted"
                    if id_tag in allowed_cards
                    else "Invalid"
                )

                response = [
                    3,
                    unique_id,
                    {
                        "idTagInfo": {
                            "status": status
                        }
                    }
                ]

            elif action == "StartTransaction":

                transaction_id = next_transaction_id

                next_transaction_id += 1

                status = (
                    "Accepted"
                    if payload.get("idTag") in allowed_cards
                    else "Invalid"
                )

                transactions[transaction_id] = {
                    "idTag": payload.get("idTag"),
                    "meterStart": payload["meterStart"],
                    "startTime": payload["timestamp"]
                }

                response = [
                    3,
                    unique_id,
                    {
                        "transactionId": transaction_id,
                        "idTagInfo": {
                            "status": status
                        }
                    }
                ]

                print(
                    "[CSMS] Transaction started:",
                    transaction_id,
                    flush=True
                )

            elif action == "StopTransaction":

                transaction_id = payload["transactionId"]

                transaction = transactions.pop(
                    transaction_id,
                    None
                )

                if transaction is not None:

                    energy = (
                        payload["meterStop"]
                        - transaction["meterStart"]
                    )

                    print(
                        "[CSMS] Transaction completed:",
                        transaction_id,
                        "Energy:",
                        energy,
                        "Wh",
                        flush=True
                    )

                    response = [3, unique_id, {}]

                else:

                    response = [
                        4,
                        unique_id,
                        "GenericError",
                        "Unknown transaction",
                        {}
                    ]
            elif action == "MeterValues":

                print(
                    "[CSMS] MeterValues:",
                    payload,
                    flush=True
                )

                response = [3, unique_id, {}]

            else:

                response = [
                    4,
                    unique_id,
                    "NotImplemented",
                    "Unsupported action",
                    {}
                ]

            response_text = json.dumps(response)

            await websocket.send(response_text)

            print("[TX]", response_text, flush=True)

    except websockets.exceptions.ConnectionClosed:

        print("[CSMS] Charger disconnected")


async def main():

    async with websockets.serve(
        handler,
        "127.0.0.1",
        9000,
        subprotocols=["ocpp1.6"]
    ):

        print(
            "[CSMS] Listening on port 9000",
            flush=True
        )

        await asyncio.Future()


asyncio.run(main())