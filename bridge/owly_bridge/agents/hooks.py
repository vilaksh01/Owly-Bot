# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""What an agent's hooks run: one event on standard input, passed to the bridge.

It runs on every step of a session, so it imports little, and it never fails loudly.
"""

import json
import os
import sys
import uuid

from owly_bridge.agents.accounts import account_label
from owly_bridge.agents.flow import flow_step
from owly_bridge.agents.questions import answered, hook_output, question_for_device, readable_hint, request_key
from owly_bridge.agents.report import activity, agent_message, todo_progress
from owly_bridge.agents.transcript import context_of, last_said, model_name
from owly_bridge.client import to_daemon
from owly_bridge.system import HOST
from owly_bridge.text import one_line


def read_stdin():
    """Claude Code sends UTF-8. Windows would otherwise read it as its local code page and fail."""
    stream = getattr(sys.stdin, "buffer", None)
    return stream.read().decode("utf-8", "replace") if stream else sys.stdin.read()


class Hook:
    """One event from an agent, and how to tell the daemon about it."""

    def __init__(self, data, args):
        self.data = data
        self.event = data.get("hook_event_name", "")
        self.agent = args.agent
        self.claude = args.agent == "claude"
        self.wait = args.wait
        self.account = account_label(args.agent, args.account)
        self.sid = str(data.get("session_id", "default"))[:12]
        # The folder the session was opened in: the agent may since have moved into a subfolder.
        self.folder = str((self.claude and os.environ.get("CLAUDE_PROJECT_DIR")) or data.get("cwd") or "")
        self.project = os.path.basename(self.folder.rstrip("/\\")) or args.agent
        self.tool = str(data.get("tool_name", "?"))
        self.tool_input = data.get("tool_input") or {}

    def report(self, state, msg=None, **extra):
        """How the session is now. What is None is left out."""
        message = agent_message(self.agent, self.account, self.sid, state, self.project if msg is None else msg)
        message.update({k: v for k, v in extra.items() if v is not None})
        if self.folder:
            message["cwd"] = self.folder  # stays on this computer: the daemon keeps it
            message["proj"] = self.project[:24]
        if self.claude:
            self.add_claude(message)
        # These three are where Claude Code can be told to stop or be handed a message.
        if self.claude and self.event in ("PreToolUse", "PostToolUse", "Stop"):
            output = hook_output(self.event, to_daemon({**message, "want": True}, wait=1) or {})
            if output:
                print(json.dumps(output))
        else:
            to_daemon(message)

    def add_claude(self, message):
        transcript = self.data.get("transcript_path")
        if transcript:
            message["tp"] = str(transcript)  # stays on this computer too
        if os.environ.get("CLAUDE_CONFIG_DIR"):
            message["folder"] = os.environ["CLAUDE_CONFIG_DIR"]  # so the daemon finds the account
        if self.event in ("PostToolUse", "Stop", "SessionStart"):
            message.update(context_of(transcript))

    def ask(self, tool, hint, **more):
        """Put a question on the device and wait for the tap. {} if nobody answered."""
        return (
            to_daemon(
                {
                    "cmd": "ask",
                    "id": uuid.uuid4().hex[:12],
                    "agent": self.agent,
                    "acct": self.account,
                    "host": HOST,
                    "sid": self.sid,
                    "key": request_key(self.data),
                    "tool": tool,
                    "hint": hint,
                    **more,
                    "wait": self.wait,
                },
                wait=self.wait,
            )
            or {}
        )


def on_permission_request(hook):
    hint = readable_hint(hook.tool, hook.tool_input)
    hook.report("waiting", f"{hook.tool} in {hook.project}", made=["wait", one_line(hint or hook.tool, 60)])
    if hint is None or not hook.claude or hook.wait <= 0:
        return  # you decide at the computer
    decision = hook.ask(hook.tool, hint).get("decision")
    if decision in ("once", "deny"):
        result = {"behavior": "allow"} if decision == "once" else {"behavior": "deny", "message": "Denied on Owly"}
        print(json.dumps({"hookSpecificOutput": {"hookEventName": "PermissionRequest", "decision": result}}))


def on_session_start(hook):
    model = hook.data.get("model")
    hook.report("idle", model=model_name(model) if model else None)


def on_stop_failure(hook):
    error = hook.data.get("error")
    if error == "rate_limit":
        hook.report("limit", event=hook.event, reply="You have hit a usage limit.")
    else:
        hook.report("failed", event=hook.event, reply=one_line(f"Stopped: {error}", 80))


def on_task(hook):
    hook.report(
        "running",
        event=hook.event,
        step={"id": str(hook.data.get("task_id", "")), "name": one_line(hook.data.get("task_subject"), 48)},
    )


def on_prompt(hook):
    asked = one_line(hook.data.get("prompt"), 140)
    hook.report("running", event=hook.event, doing="Thinking", task=asked, made=["ask", asked])


def on_tool(hook):
    """Says what is happening. Prints nothing unless you answered a question on Owly, so it decides nothing."""
    todo = todo_progress(hook.tool_input.get("todos")) if hook.tool == "TodoWrite" else None
    said = one_line(last_said(hook.data.get("transcript_path")), 200) if hook.claude else ""
    hook.report(
        "running",
        event=hook.event,
        doing=activity(hook.tool, hook.tool_input),
        todo=todo or None,
        made=flow_step(hook.tool, hook.tool_input) or None,
        said=said or None,
    )
    asked = question_for_device(hook.tool_input) if hook.tool == "AskUserQuestion" and hook.claude else None
    if not asked or hook.wait <= 0:
        return
    question, labels = asked
    hook.report("waiting", f"a question in {hook.project}")
    reply = hook.ask("Question", question, options=labels)
    choice = reply.get("choice")
    if reply.get("decision") == "option" and isinstance(choice, int) and 0 <= choice < len(labels):
        print(json.dumps(answered(hook.tool_input, question, labels[choice])))


def on_tool_done(hook):
    hook.report("running", event=hook.event, key=request_key(hook.data))


def on_tool_failed(hook):
    if hook.data.get("is_interrupt"):
        on_interrupt(hook)
    else:
        failed = one_line(f"{hook.data.get('tool_name', 'A step')} failed", 48)
        hook.report("running", event=hook.event, doing=failed)


def on_interrupt(hook):
    hook.report("idle", "Interrupted", event=hook.event)


def on_notification(hook):
    if hook.data.get("notification_type") in ("permission_prompt", "elicitation_dialog"):
        hook.report("waiting", f"needs you: {hook.project}")


def on_stop(hook):
    full = str(hook.data.get("last_assistant_message") or "")[:20000]
    reply = one_line(full, 220)
    hook.report("done", event=hook.event, made=["done", reply[:200]], reply=reply or None, full=full if reply else None)


def on_helper(hook):
    hook.report(
        "running", event=hook.event, doing=one_line("Helper: " + str(hook.data.get("agent_type") or "agent"), 48)
    )


HOOKS = {
    "SessionStart": on_session_start,
    "UserPromptSubmit": on_prompt,
    "PreToolUse": on_tool,
    "PermissionRequest": on_permission_request,
    "PostToolUse": on_tool_done,
    "PostToolUseFailure": on_tool_failed,
    "TaskCreated": on_task,
    "TaskCompleted": on_task,
    "SubagentStart": on_helper,
    "SubagentStop": lambda hook: hook.report("running", event=hook.event, doing="Helper finished"),
    "PreCompact": lambda hook: hook.report("running", event=hook.event, doing="Making room"),
    "Notification": on_notification,
    "Interrupt": on_interrupt,
    "Stop": on_stop,
    "StopFailure": on_stop_failure,
    "SessionEnd": lambda hook: hook.report("gone", event=hook.event),
}


def run_hook(args):
    try:
        data = json.loads(read_stdin())
    except ValueError:
        return
    handle = HOOKS.get(data.get("hook_event_name", ""))
    if handle:
        handle(Hook(data, args))
