# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Owly as a gadget of your own Muse (Linux, with Meta's client)."""

import os
import sys
from pathlib import Path

from owly_bridge.mcp import MCP_TOOLS, mcp_call

MUSE_DIR = Path.home() / ".owly" / "muse"
MUSE_GUIDE = """# Owly

Owly is a desk pet with a small touch screen that sits beside its owner. Use it for what the owner should see or decide
right away: a finished job, a reminder, a yes or no. Keep the words few. `owly.run_app` puts a small program on the
screen; the owner has to allow each one with a tap, so say in chat what it will do first. If Owly does not answer, its
bridge is not running or it is out of reach: tell the owner rather than trying again."""


class MuseCommands:
    """What Muse may do: the three things any AI app may, and nothing else on this computer."""

    NAMES = {tool["name"].replace("owl_", "owly.", 1): tool for tool in MCP_TOOLS}

    def specs(self, **_):
        return {
            name: {
                "description": tool["description"],
                "required": tool["inputSchema"]["properties"],
                "optional": {},
                "timeout_ms": 140000,
            }
            for name, tool in self.NAMES.items()
        }

    def run(self, name, params, timeout_ms=None, **_):
        if name not in self.NAMES:
            return {"ok": False, "error": f"Owly has no command {name}"}
        try:
            # Nobody watches what Muse sends as they would in an AI app on this computer, so a program needs a yes.
            if (
                name == "owly.run_app"
                and mcp_call("owl_ask", {"action": "Muse app", "detail": params.get("name", "")}, "muse") != "yes"
            ):
                raise ValueError("The owner did not allow it")
            return {"ok": True, "payload": {"result": mcp_call(self.NAMES[name]["name"], params, "muse")}}
        except ValueError as error:
            return {"ok": False, "error": str(error)}


def run_muse(args):
    """Makes Owly a gadget of the owner's own Muse, with Meta's client and the owner's own SDK token."""
    if not sys.platform.startswith("linux"):
        sys.exit("Meta's gadget client needs Linux, such as a Raspberry Pi, with Owly's bridge running on it.")
    MUSE_DIR.mkdir(parents=True, exist_ok=True)
    MUSE_DIR.chmod(0o700)
    for name, value in (("STATE_DIR", MUSE_DIR), ("SOCKET", MUSE_DIR / "socket")):  # apart from any gadget of Meta's
        os.environ["MUSEGADGET_" + name] = str(value)
    try:
        from musegadget import config, identity, pair, service
    except ImportError as error:
        sys.exit(f"Meta's gadget client is not installed for this Python ({error}). See docs/AUTOMATION.md.")
    token = MUSE_DIR / config.SDK_TOKEN_FILE
    if args.token:
        import getpass

        with open(os.open(token, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f:
            f.write(getpass.getpass("Your SDK token, from gadgets.muse.ai/settings/sdk-tokens: ").strip())
    try:
        key = config.sdk_token()
    except ValueError as error:
        sys.exit(f"{error}\nRun: owly.py muse --token")
    if not key:
        sys.exit("Muse needs an SDK token of your own. Read gadgets.muse.ai/sdk-terms, then run: owly.py muse --token")
    if args.pair or not (MUSE_DIR / config.PAIRING_FILE).exists():

        def tell(window):
            print(
                f"In the Muse app, allow community devices, add a device and choose {window.ble_name}.\n"
                "Muse will be able to show messages, ask you questions and offer apps on Owly, and nothing else here."
            )

        try:
            result = pair.pair(on_open=tell, force=args.pair)
        except pair.BluetoothUnavailable as error:
            sys.exit(str(error))
        if result.outcome is not pair.PairOutcome.PAIRED:
            sys.exit(f"Not paired: {result.sdk_token_problem or result.outcome.value.replace('_', ' ')}")
    print("Owly is a gadget of your Muse. Stop with Ctrl-C.")

    def owly_service(**given):
        return service.Service(
            display_name="Owly", model_id="owly-core2", model_name="Owly on M5Stack Core2", guide=MUSE_GUIDE, **given
        )

    service.run_service(identity.load_or_create(), MuseCommands(), key, owly_service)
