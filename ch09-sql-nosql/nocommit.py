# commit을 빼먹었을 때: 같은 연결에서는 보이지만 다른 연결에서는 보이지 않는다
from common import mysql_connect
a, b = mysql_connect(), mysql_connect()
ca, cb = a.cursor(), b.cursor()
cb.execute("SET SESSION TRANSACTION ISOLATION LEVEL REPEATABLE READ")
ca.execute("INSERT INTO kv (k, v) VALUES ('tmp:1', 'x')")
ca.execute("SELECT COUNT(*) FROM kv WHERE k='tmp:1'"); print("conn A:", ca.fetchone()[0])
cb.execute("SELECT COUNT(*) FROM kv WHERE k='tmp:1'"); print("conn B:", cb.fetchone()[0])
a.close()   # commit 없이 닫으면 취소된다
b.rollback(); cb.execute("SELECT COUNT(*) FROM kv WHERE k='tmp:1'"); print("after close:", cb.fetchone()[0])
b.close()
