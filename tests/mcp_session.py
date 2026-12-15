"""Connect with a real MCP client and exercise the local, private tool surface."""
import asyncio
import base64
from pathlib import Path
import sys

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client

ROOT = Path(__file__).resolve().parents[1]


async def wilds():
    args = [str(ROOT / "tools/uw.py"), "mcp", "--island"]
    async with stdio_client(StdioServerParameters(command=sys.executable, args=args)) as streams:
        async with ClientSession(*streams) as client:
            await client.initialize()
            assert "survey" in {t.name for t in (await client.list_tools()).tools}
            result = await client.call_tool("survey", {"seat": 1, "radius": 3, "goal_xz": [0, 0]})
            assert not result.isError, result.content
            grid = result.structuredContent
            assert grid["tick"] == 0 and len(grid["rows"]) == 7
            assert grid["route"]["status"] == "restricted"
            assert (await client.call_tool("survey", {"step_m": 0})).isError
            assert (await client.call_tool("observe", {})).structuredContent["tick"] == 0
            print("MCP island survey passed / bounds and read-only queries")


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
            description = await ask("describe")
            assert description["ticks_per_second"] == 60
            assert description["practice"]["spares"] == ["auto", "none", "lure", "seals"]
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
                                levels=["standard", "veteran"], spares=["lure", "seals"])
            assert opening["players"][0]["role"] == "alien"
            assert not any(p["carrying"] or p["seals_fitted"] for p in opening["players"])
            prep = await ask("step", ticks=description["prepare_ticks"], p0={"bot": True}, p1={"bot": True})
            left, right = prep["state"]["players"]
            assert left["lure_ready"] and right["seals_fitted"]
            assert any(e.get("action") == "fit_seals" and e["seat"] == 1 for e in prep["events"])
            swipe = await ask("step", p0={"buttons": ["strike"]})
            assert swipe["state"]["players"][0]["strike_held"]
            finished = await ask("step", ticks=11000, until="result", p0={"bot": True}, p1={"bot": True})
            assert finished["state"]["phase"] == "result" and finished["events"][-1]["phase"] == "result"
            assert [p["policy"] for p in finished["pilots"]] == ["flank", "rush"]
            assert await ask("reset") == initial
            print("MCP session passed / " + ", ".join(sorted(names)))


if __name__ == "__main__":
    if "--render" not in sys.argv:
        asyncio.run(asyncio.wait_for(wilds(), timeout=30))
    if "--island" not in sys.argv:
        asyncio.run(asyncio.wait_for(test("--render" in sys.argv), timeout=90))
