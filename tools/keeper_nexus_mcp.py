#!/usr/bin/env python3
"""Expose Keeper Nexus's local game-assist API over MCP stdio."""

import argparse
import json
import socket
import sys


PROTOCOL_VERSIONS = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
COORDINATE = {"type": "integer", "minimum": 0}
SLICE_SIZE = {"type": "integer", "minimum": 1, "maximum": 16}
TOOLS = {
    "keeper_status": {
        "description": "Read the current Keeper Nexus turn, Heart, resources, troop counts, and map dimensions.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
        "annotations": {"readOnlyHint": True},
    },
    "keeper_map": {
        "description": (
            "Read a rectangle of explored terrain and current dig orders, in zero-based slab coordinates. "
            "Rows run south and columns east. Terrain: ? unexplored, D dirt, G gold, J gems, # wall, "
            "~ water, ^ lava, + owned floor, . other floor, R owned room, r other room. "
            "Dig orders use x for marked tiles and ? for unexplored tiles."
        ),
        "inputSchema": {
            "type": "object",
            "properties": {"x": COORDINATE, "y": COORDINATE, "width": SLICE_SIZE, "height": SLICE_SIZE},
            "required": ["x", "y", "width", "height"],
            "additionalProperties": False,
        },
        "annotations": {"readOnlyHint": True},
    },
    "keeper_set_dig": {
        "description": (
            "Queue one standard worker dig order on an explored tile, or clear its mark. "
            "Uses zero-based slab coordinates. A queued order is applied on the next available game turn."
        ),
        "inputSchema": {
            "type": "object",
            "properties": {"x": COORDINATE, "y": COORDINATE, "marked": {"type": "boolean"}},
            "required": ["x", "y", "marked"],
            "additionalProperties": False,
        },
        "annotations": {"idempotentHint": True},
    },
}


class KeeperConnection:
    def __init__(self, port):
        self.port = port
        self.socket = None
        self.reader = None
        self.ack = 0

    def close(self):
        if self.reader is not None:
            self.reader.close()
            self.reader = None
        if self.socket is not None:
            self.socket.close()
            self.socket = None

    def request(self, action, arguments):
        self.ack += 1
        request = json.dumps({"action": action, "ack": self.ack, **arguments}, separators=(",", ":"))
        try:
            if self.socket is None:
                self.socket = socket.create_connection(("127.0.0.1", self.port), timeout=3)
                self.reader = self.socket.makefile("rb")
            self.socket.sendall(request.encode("utf-8") + b"\n")
            while True:
                line = self.reader.readline(4096)
                if not line:
                    raise ConnectionError("Keeper Nexus closed the connection")
                reply = json.loads(line)
                if reply.get("ack") == self.ack:
                    break
        except (OSError, ValueError) as error:
            self.close()
            raise RuntimeError(
                f"Keeper Nexus is unavailable on localhost:{self.port}. "
                "Enable MCP Assist in a running single-player dungeon."
            ) from error
        if not reply.get("success"):
            raise RuntimeError(reply.get("error", "Keeper Nexus rejected the request").replace("_", " "))
        return reply.get("data", {})


def call_tool(connection, name, arguments):
    schema = TOOLS[name]["inputSchema"]
    properties = schema["properties"]
    if not isinstance(arguments, dict) or set(arguments) != set(properties):
        raise ValueError("Supply the parameters defined by the tool's input schema.")
    for key, value in arguments.items():
        rule = properties[key]
        if rule["type"] == "boolean":
            if type(value) is not bool:
                raise ValueError(f"{key} must be a boolean.")
        elif type(value) is not int or not rule["minimum"] <= value <= rule.get("maximum", 2147483647):
            raise ValueError(f"{key} must be an integer within the declared bounds.")
    return connection.request(name.replace("keeper_", "mcp_", 1), arguments)


def dispatch(connection, message):
    method = message.get("method")
    params = message.get("params", {})
    if method == "initialize":
        version = params.get("protocolVersion")
        return {
            "protocolVersion": version if version in PROTOCOL_VERSIONS else PROTOCOL_VERSIONS[0],
            "capabilities": {"tools": {}},
            "serverInfo": {"name": "keeper-nexus", "version": "1.0.0"},
        }
    if method == "ping":
        return {}
    if method == "tools/list":
        return {"tools": [{"name": name, **tool} for name, tool in TOOLS.items()]}
    if method == "tools/call":
        name = params.get("name")
        if name not in TOOLS:
            raise ValueError("Unknown tool.")
        try:
            data = call_tool(connection, name, params.get("arguments", {}))
        except RuntimeError as error:
            return {"isError": True, "content": [{"type": "text", "text": str(error)}]}
        return {"content": [{"type": "text", "text": json.dumps(data)}]}
    raise LookupError("Method not found.")


def serve(connection):
    for line in sys.stdin:
        try:
            message = json.loads(line)
        except ValueError:
            reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "Parse error."}}
        else:
            if not isinstance(message, dict) or message.get("jsonrpc") != "2.0" or not isinstance(message.get("method"), str):
                request_id = message.get("id") if isinstance(message, dict) else None
                reply = {"jsonrpc": "2.0", "id": request_id, "error": {"code": -32600, "message": "Invalid request."}}
            elif "id" not in message:
                continue
            else:
                reply = {"jsonrpc": "2.0", "id": message["id"]}
                try:
                    if not isinstance(message.get("params", {}), dict):
                        raise ValueError("Expected an object in params.")
                    reply["result"] = dispatch(connection, message)
                except LookupError as error:
                    reply["error"] = {"code": -32601, "message": str(error)}
                except (ValueError, TypeError) as error:
                    reply["error"] = {"code": -32602, "message": str(error)}
        print(json.dumps(reply, separators=(",", ":")), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=5599)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")
    connection = KeeperConnection(args.port)
    try:
        serve(connection)
    finally:
        connection.close()


if __name__ == "__main__":
    main()
