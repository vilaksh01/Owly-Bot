# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What the device can answer or ask of a session: permission, a question's options, stop, and a message."""

import hashlib
import json

# Approving from a tiny screen is only safe if you can read the whole request there.
REMOTE_TOOLS = {"Bash", "PowerShell", "Read", "Glob", "Grep", "WebFetch", "WebSearch"}
MAX_HINT = 120


def question_for_device(tool_input):
    """(question, [labels]) if Claude's question fits on the device whole, else None: one
    question, pick one, two to four short answers."""
    try:
        questions = tool_input["questions"]
        if len(questions) != 1 or questions[0].get("multiSelect"):
            return None
        text = str(questions[0]["question"])
        labels = [str(option["label"]) for option in questions[0]["options"]]
    except (KeyError, TypeError, AttributeError):
        return None
    if not 2 <= len(labels) <= 4 or len(text) > 140 or any(len(label) > 34 for label in labels):
        return None
    return text, labels


def answered(tool_input, question, label):
    """What a PreToolUse hook prints to answer the question for you."""
    return {
        "hookSpecificOutput": {
            "hookEventName": "PreToolUse",
            "permissionDecision": "allow",
            "updatedInput": {**tool_input, "answers": {question: label}},
        }
    }


def hook_output(event, reply):
    """What a hook prints so that Claude Code does what was asked on the device, or None."""
    if reply.get("halt") and event in ("PreToolUse", "PostToolUse"):
        out = {"continue": False, "stopReason": "Stopped from Owly"}
        if event == "PreToolUse":  # ending the turn alone would still let this call run
            out["hookSpecificOutput"] = {
                "hookEventName": event,
                "permissionDecision": "deny",
                "permissionDecisionReason": "Stopped from Owly",
            }
        return out
    if reply.get("say"):
        words = f"Message from the user, sent from their Owly device: {reply['say']}"
        if event == "PostToolUse":
            return {"hookSpecificOutput": {"hookEventName": event, "additionalContext": words}}
        if event == "Stop":  # it was about to finish: carry on with this instead
            return {"decision": "block", "reason": words}
    return None


def request_key(data):
    raw = json.dumps([data.get("tool_name"), data.get("tool_input")], sort_keys=True)
    return hashlib.sha1(raw.encode()).hexdigest()[:12]


def readable_hint(tool, tool_input):
    """The full request as short printable text, or None if it cannot be shown completely."""
    if tool not in REMOTE_TOOLS:
        return None
    for field in ("command", "file_path", "url", "query", "pattern"):
        if field in tool_input:
            text = str(tool_input[field])
            if field == "pattern" and tool_input.get("path"):
                text += " in " + str(tool_input["path"])
            break
    else:
        return None
    if len(text) > MAX_HINT or not text.isascii() or any(c < " " for c in text):
        return None
    return text
