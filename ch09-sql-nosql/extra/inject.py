"""PyMySQL의 매개변수로 작은따옴표가 있는 키를 조회한다."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import mysql_connect

sql = "SELECT k FROM kv WHERE k = %s"
print("query :", sql)
conn = mysql_connect()
try:
    with conn.cursor() as cur:
        for key in ("user:1", "O'Neil"):
            cur.execute(sql, (key,))
            print(f"{key}:", [row[0] for row in cur.fetchall()])
finally:
    conn.close()
