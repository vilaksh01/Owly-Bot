# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Words cut to fit a small screen."""

import re


def ago(seconds):
    if seconds < 60:
        return "now"
    if seconds < 3600:
        return f"{int(seconds // 60)}m"
    return f"{int(seconds // 3600)}h" if seconds < 172800 else f"{int(seconds // 86400)}d"


def one_line(text, limit):
    """Text for a small screen: no Markdown marks, no line breaks."""
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", str(text or ""))  # links keep their words
    text = re.sub(r"[`*#>]+|^\s*[-+] ", " ", text, flags=re.MULTILINE)
    return " ".join(text.split())[:limit]
