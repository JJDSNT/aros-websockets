"""wait-port.py HOST PORT [SECONDS] - wait until a TCP connection is accepted."""
import socket
import sys
import time

end = time.time() + float(sys.argv[3] if len(sys.argv) > 3 else 90)
while time.time() < end:
    try:
        socket.create_connection((sys.argv[1], int(sys.argv[2])), 2).close()
        sys.exit(0)
    except OSError:
        time.sleep(0.3)
sys.exit(1)
