"""memtouch.py: MiB 단위 메모리를 잡고 모든 Page에 한 번씩 써서 실제로 쓰게 만든다
usage: python memtouch.py MiB"""
import os
import sys
import time

if len(sys.argv) != 2 or not sys.argv[1].isdigit() or not 1 <= int(sys.argv[1]) <= 300:
    sys.exit(__doc__)
mb = int(sys.argv[1])
t = time.perf_counter()
buf = bytearray(mb * 1024 * 1024)
for i in range(0, len(buf), os.sysconf("SC_PAGE_SIZE")):       # Page마다 한 바이트씩 쓴다
    buf[i] = 1
print(f"touched {mb} MiB in {time.perf_counter() - t:.2f}s")
