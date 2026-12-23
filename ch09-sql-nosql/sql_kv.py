"""sql_kv.py: kvd의 SET, GET, DEL을 MySQL kv 테이블로 구현한다
usage: python sql_kv.py set KEY VALUE | get KEY | del KEY | list"""
import sys
from common import mysql_connect

def main():
    counts = {"set": 2, "get": 1, "del": 1, "list": 0}
    if len(sys.argv) < 2 or len(sys.argv) - 2 != counts.get(sys.argv[1]):
        sys.exit(__doc__)
    cmd, args = sys.argv[1], sys.argv[2:]
    conn = mysql_connect()
    try:
        with conn.cursor() as cur:
            if cmd == "set":
                n = cur.execute("INSERT INTO kv (k, v) VALUES (%s, %s) "
                                "AS incoming ON DUPLICATE KEY UPDATE v = incoming.v", (args[0], args[1]))
                conn.commit()                       # commit해야 다른 연결에 보인다
                print({1: "created", 2: "updated", 0: "unchanged"}[n])
            elif cmd == "get":
                cur.execute("SELECT v FROM kv WHERE k = %s", (args[0],))
                row = cur.fetchone()
                print(row[0] if row else "NOT_FOUND")
            elif cmd == "del":
                n = cur.execute("DELETE FROM kv WHERE k = %s", (args[0],))
                conn.commit()
                print("deleted" if n else "NOT_FOUND")
            elif cmd == "list":
                cur.execute("SELECT k, v, updated_at FROM kv ORDER BY k")
                for k, v, t in cur.fetchall():
                    print(k, v, t)
    finally:
        conn.close()

if __name__ == "__main__":
    main()
