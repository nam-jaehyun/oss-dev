"""fill.py: 1 KiB 값을 Key 5000개에 써서 maxmemory를 넘겨 본다
usage: python extra/fill.py 6380|6381"""
import sys
import redis

policies = {"6380": "noeviction", "6381": "allkeys-lru"}
if len(sys.argv) != 2 or sys.argv[1] not in policies:
    sys.exit(__doc__)
port = sys.argv[1]
r = redis.Redis(host="127.0.0.1", port=int(port), decode_responses=True,
                socket_connect_timeout=3, socket_timeout=5)
if (r.config_get("maxmemory").get("maxmemory") != str(3 * 1024 * 1024)
        or r.config_get("maxmemory-policy").get("maxmemory-policy") != policies[port]
        or r.dbsize() or r.info("keyspace")):
    sys.exit("expected a fresh practice instance with the selected memory policy")
value = "x" * 1024
written = 0
try:
    for i in range(5000):
        r.set(f"fill:{i}", value)
        written += 1
except redis.exceptions.OutOfMemoryError as e:
    print("error after", written, "keys:", e)
print("written:", written, "dbsize:", r.dbsize())
