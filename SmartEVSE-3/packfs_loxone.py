# PlatformIO pre-script: package only the no-MQTT web interface for Loxone.
import os
import runpy

key = "SMARTEVSE_PACK_PROFILE"
previous = os.environ.get(key)
try:
    os.environ[key] = "loxone-complete"
    runpy.run_path("packfs.py", run_name="__main__")
finally:
    if previous is None:
        os.environ.pop(key, None)
    else:
        os.environ[key] = previous
