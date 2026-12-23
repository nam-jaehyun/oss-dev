"""lockwait.py: 연결 A가 Commit하지 않은 행을 연결 B가 바꾸려 하면 Lock을 기다린다
usage: python extra/lockwait.py   (ch09 디렉터리에서)"""
import os
import sys
import time
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import pymysql
from common import mysql_connect

a, b = mysql_connect(), mysql_connect()
ca, cb = a.cursor(), b.cursor()
cb.execute("SET SESSION innodb_lock_wait_timeout = 2")   # 기본 50초를 2초로
ca.execute("UPDATE accounts SET points = points - 1000 WHERE user_id = 'user:1' AND points = 7000")
if ca.rowcount != 1:
    a.rollback()
    a.close(); b.close()
    sys.exit("expected 7000 points after step 4")
print("A: update user:1 (no commit)")
t = time.monotonic()
try:
    cb.execute("UPDATE accounts SET points = points + 500 WHERE user_id = 'user:1'")
except pymysql.err.OperationalError as e:
    if e.args[0] != 1205:
        a.rollback(); b.rollback()
        raise
    print(f"B: waited {time.monotonic() - t:.1f}s -> {e.args[0]} {e.args[1]}")
    b.rollback()
else:
    a.rollback(); b.rollback()
    sys.exit("expected a lock timeout")
a.commit()
print("A: commit")
t = time.monotonic()
cb.execute("UPDATE accounts SET points = points + 500 WHERE user_id = 'user:1'")
b.commit()
print(f"B: update ok after {time.monotonic() - t:.2f}s")
cb.execute("SELECT points FROM accounts WHERE user_id = 'user:1'")
print("user:1 points:", cb.fetchone()[0])
a.close(); b.close()
