#!/usr/bin/env python3
"""Round 196m (issue #465): the official MCP Python SDK (pip package "mcp") against `LYNX --mcp`: an independent client.

  <venv>/bin/python tests/mcp/sdk_client.py <LYNX>      (LYNX running with MCP on, the same LYNX_PROFILE_DIR)

Last line: "PASS ..." or "FAIL ...". Run only on GitHub's machines (a downloaded package).
"""
import asyncio
import json
import os
import sys


async def run(app):
    from mcp import ClientSession, StdioServerParameters
    from mcp.client.stdio import stdio_client

    params = StdioServerParameters(command=app, args=["--mcp"], env=dict(os.environ))
    async with stdio_client(params) as (read, write):
        async with ClientSession(read, write) as session:
            init = await session.initialize()
            tools = await session.list_tools()
            names = [t.name for t in tools.tools]
            result = await session.call_tool("get_project_info", {})
            text = result.content[0].text if result.content else ""
            data = json.loads(text) if not result.isError else {}
            version = getattr(init, "protocolVersion", "?")
            ok = "get_project_info" in names and "add_notes" in names and not result.isError and "bpm" in data
            print(("PASS" if ok else "FAIL"), f"SDK protocol {version}, {len(names)} tools, bpm {data.get('bpm')}, isError {result.isError}",
                  text[:120] if result.isError else "")


def main():
    try:
        import importlib.metadata
        print("mcp package", importlib.metadata.version("mcp"))
    except Exception:  # (only for the log)
        pass
    try:
        asyncio.run(asyncio.wait_for(run(sys.argv[1]), 45))
    except Exception as e:  # the verdict line, whatever went wrong (the innermost errors of an exception group)
        import traceback
        traceback.print_exc()
        inner = [e]
        while inner and hasattr(inner[0], "exceptions"):
            inner = list(inner[0].exceptions)
        print("FAIL", "; ".join(f"{type(x).__name__}: {str(x)[:300]}" for x in inner))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
