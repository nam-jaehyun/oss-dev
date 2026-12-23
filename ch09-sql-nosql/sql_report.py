"""sql_report.py: 사용자별 주문 수와 합계 (GROUP BY ... HAVING)"""
from common import mysql_connect

conn = mysql_connect()
with conn.cursor() as cur:
    cur.execute("""
        SELECT user_id, COUNT(*) AS n, SUM(price) AS total
        FROM orders
        GROUP BY user_id
        HAVING total >= 50000
        ORDER BY total DESC""")
    for user_id, n, total in cur.fetchall():
        print(user_id, n, total)
conn.close()
