"""Connect with a real MCP client and exercise the local, private tool surface."""
import asyncio
import base64
from pathlib import Path
import sys

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client

ROOT = Path(__file__).resolve().parents[1]


async def test(render):
    command = [str(ROOT / "tools/uw.py"), "mcp"]
    if render:
        command.append("--render")
    params = StdioServerParameters(command=sys.executable, args=command)
    async with stdio_client(params) as streams:
        async with ClientSession(*streams) as client:
            await client.initialize()
            names = {t.name for t in (await client.list_tools()).tools}
            assert names == {"describe", "level", "reset", "step", "expect", "observe"} | (
                {"screenshot"} if render else set()), names

            async def ask(name, **fields):
                result = await client.call_tool(name, fields)
                assert not result.isError, result.content
                return result.structuredContent
            assert (await ask("describe"))["ticks_per_second"] == 60
            assert len((await ask("level"))["spawns"]) == 2
            initial = await ask("observe")
            assert initial["tick"] == 0
            reply = await ask("step", ticks=80, p0={"forward": 1, "yaw": 10})
            assert reply["state"]["players"][0]["nearby"] == [0]
            bad = await client.call_tool("step", {"ticks": 0})
            assert bad.isError and (await ask("observe"))["tick"] == 80
            await ask("step", p0={"buttons": ["interact"]})
            assert (await ask("expect", path="/players/0/carrying", equals=True))["tick"] == 81
            bad = await client.call_tool("expect", {"path": "/tick", "equals": 80})
            assert bad.isError and "tick 81" in bad.content[0].text
            if render:
                result = await client.call_tool("screenshot", {"seat": 0, "hud": True})
                assert not result.isError, result.content
                image = base64.b64decode(result.content[0].data)
                assert image.startswith(b"\x89PNG\r\n\x1a\n")
                output = ROOT / "out/checks/mcp-pickup.png"
                output.parent.mkdir(exist_ok=True, parents=True)
                output.write_bytes(image)
                side = await client.call_tool("screenshot", {"camera": "right"})
                assert not side.isError and base64.b64decode(side.content[0].data) != image
                bad = await client.call_tool("screenshot", {"camera": "right", "hud": True})
                assert bad.isError
                assert (await ask("observe"))["tick"] == 81
            opening = await ask("reset", seed=21, swapped=True, tactics=["flank", "rush"],
                                levels=["standard", "veteran"])
            assert opening["players"][0]["role"] == "alien"
            finished = await ask("step", ticks=11000, until="result", p0={"bot": True}, p1={"bot": True})
            assert finished["state"]["phase"] == "result" and finished["events"][-1]["phase"] == "result"
            assert [p["policy"] for p in finished["pilots"]] == ["flank", "rush"]
            assert await ask("reset") == initial
            print("MCP session passed / " + ", ".join(sorted(names)))


if __name__ == "__main__":
    asyncio.run(asyncio.wait_for(test("--render" in sys.argv), timeout=90))
