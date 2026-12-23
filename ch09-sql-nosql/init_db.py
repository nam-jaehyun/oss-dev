"""init_db.py: schema.sql의 문장을 차례로 실행해 테이블과 예시 데이터를 만든다"""
from common import mysql_connect

def statements(path):
    sql = "\n".join(l for l in open(path) if not l.lstrip().startswith("--"))
    return [s.strip() for s in sql.split(";") if s.strip()]

conn = mysql_connect()
with conn.cursor() as cur:
    cur.execute("SHOW TABLES")
    if cur.fetchone():
        conn.close()
        raise SystemExit("expected an empty kvd database")
    print("database: kvd (empty)")
    for stmt in statements("schema.sql"):
        cur.execute(stmt)
        print("ok:", stmt.split("(")[0].split("\n")[0][:40])
conn.commit()
conn.close()
