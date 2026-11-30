# SPDX-License-Identifier: GPL-3.0-or-later
import os
import subprocess
import sys
import time

if "XGP_TEST_MODEM_READY_FD" in os.environ:
    fd = int(os.environ["XGP_TEST_MODEM_READY_FD"])
    if sys.argv[1:] == ["backend"]:
        os.write(fd, b"1")
        time.sleep(60)
    else:
        subprocess.run([sys.executable, __file__, "backend"], pass_fds=(fd,), check=True)
else:
    print("revision:FM350:test")
    print("isp:Test carrier")
    print("band:n78")
    print("signal0name:RSRP")
    print("signal0min:-140")
    print("signal0max:-44")
    print("signal0value:-80")
    print("signal0unit:-80 dBm")
