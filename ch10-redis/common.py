"""common.py: db.env를 읽어 MySQL 연결을 만든다"""
import os
import pymysql

def load_env(path="db.env"):
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#"):
                k, v = line.split("=", 1)
                os.environ[k] = v

load_env()
if (os.environ.get("MYSQL_HOST"), os.environ.get("MYSQL_PORT"), os.environ.get("MYSQL_DB"),
    os.environ.get("MYSQL_USER"), os.environ.get("REDIS_HOST"), os.environ.get("REDIS_PORT")) != (
    "127.0.0.1", "3307", "kvd", "kvd", "127.0.0.1", "6379"):
    raise SystemExit("use the local ch10 practice databases")

def mysql_connect():
    return pymysql.connect(host=os.environ["MYSQL_HOST"], port=int(os.environ["MYSQL_PORT"]),
                           user=os.environ["MYSQL_USER"], password=os.environ["MYSQL_PASSWORD"],
                           database=os.environ["MYSQL_DB"], autocommit=False,
                           charset="utf8mb4", connect_timeout=5)
