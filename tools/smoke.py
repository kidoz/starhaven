"""Run both acceptance legs against one disposable save profile."""
import os
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory(prefix="starhaven-smoke-") as directory:
    env = dict(os.environ, STARHAVEN_SMOKE_PROFILE=directory)
    for mode in ("--smoke-new", "--smoke-load"):
        subprocess.run([sys.argv[1], mode, *sys.argv[2:]], env=env, check=True)
