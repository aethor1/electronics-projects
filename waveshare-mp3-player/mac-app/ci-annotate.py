import os
import re
import subprocess
import sys
from collections import deque
from pathlib import Path


def escape(value):
    return str(value).replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


command = sys.argv[1:]
workspace = Path(os.environ.get("GITHUB_WORKSPACE", Path.cwd())).resolve()
diagnostic = re.compile(r"^(.+?\.(?:swift|h|cpp)):(\d+)(?::(\d+))?:\s*(?:fatal )?error:\s*(.*)")
seen = set()
tail = deque(maxlen=15)
with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace") as process:
    for line in process.stdout:
        print(line, end="", flush=True)
        tail.append(line)
        match = diagnostic.match(line)
        if match and match.group(0) not in seen:
            seen.add(match.group(0))
            filename, row, column, message = match.groups()
            path = Path(filename).resolve()
            if path.is_relative_to(workspace):
                path = path.relative_to(workspace)
            field = escape(path.as_posix()).replace(":", "%3A").replace(",", "%2C")
            print(f"::error file={field},line={row},col={column or 1}::{escape(message)}", flush=True)
    result = process.wait()
if result and not seen:
    print(f"::error::{escape(' '.join(command))} failed with exit code {result}.%0A{escape("".join(tail))}")
sys.exit(result if result >= 0 else 128 - result)
