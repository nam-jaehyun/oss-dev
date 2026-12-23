"""transfer.py: 포인트 이체를 Transaction으로 묶는다
usage: python transfer.py FROM TO AMOUNT [--crash]
  --crash: 출금한 뒤 입금 전에 예외를 일으켜 Rollback을 확인한다"""
import sys
import pymysql
from common import mysql_connect

def show(cur):
    cur.execute("SELECT user_id, points FROM accounts ORDER BY user_id")
    print("  ".join(f"{u}={p}" for u, p in cur.fetchall()))

def main():
    if len(sys.argv) not in (4, 5) or (len(sys.argv) == 5 and sys.argv[4] != "--crash"):
        sys.exit(__doc__)
    src, dst, raw = sys.argv[1:4]
    if not (raw.isascii() and raw.isdigit() and len(raw) <= 10 and 0 < int(raw) <= 2147483647):
        sys.exit("amount must be a positive INT")
    if not src or not dst or src == dst:
        sys.exit("use two distinct accounts")
    amount = int(raw)
    crash = len(sys.argv) == 5
    conn = mysql_connect()                          # autocommit=False
    cur = conn.cursor()
    status = 0
    try:
        for account in sorted((src, dst)):
            cur.execute("SELECT user_id FROM accounts WHERE user_id = %s FOR UPDATE", (account,))
            if cur.fetchone() is None:
                raise RuntimeError("account not found")
        print("before:", end=" "); show(cur)
        cur.execute("UPDATE accounts SET points = points - %s WHERE user_id = %s", (amount, src))
        if cur.rowcount != 1:
            raise RuntimeError("withdraw failed")
        if crash:
            raise RuntimeError("crash after withdraw")
        cur.execute("UPDATE accounts SET points = points + %s WHERE user_id = %s", (amount, dst))
        if cur.rowcount != 1:
            raise RuntimeError("deposit failed")
        conn.commit()                               # 두 UPDATE를 함께 반영
        print("commit")
    except (pymysql.MySQLError, RuntimeError) as e:
        conn.rollback()                             # 두 UPDATE를 함께 취소
        print("rollback:", e)
        status = 1
    print("after: ", end=" "); show(cur)
    conn.close()
    return status

if __name__ == "__main__":
    sys.exit(main())
