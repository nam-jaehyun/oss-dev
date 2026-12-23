"""mongo_kv.py: 같은 kvd 데이터를 MongoDB Document로 저장하고 조회한다"""
import os
from pymongo import MongoClient, ASCENDING
import common  # db.env 읽기

client = MongoClient(os.environ["MONGO_URL"], serverSelectionTimeoutMS=3000, directConnection=True)
kv = client.kvd.kv                                  # Database kvd, Collection kv
if {"kv", "orders"}.intersection(client.kvd.list_collection_names()):
    client.close()
    raise SystemExit("use a fresh practice database")
client.kvd.create_collection("kv")
client.kvd.create_collection("orders")

# 값의 모양이 Key마다 달라도 된다 (필드별 검증 규칙을 따로 설정하지 않은 예)
kv.insert_many([
    {"_id": "user:1", "value": "kim"},
    {"_id": "user:2", "value": "park", "tags": ["vip"]},
    {"_id": "cart:7", "value": {"items": 3, "total": 42000}},
])
print("count:", kv.count_documents({}))
print("get  :", kv.find_one({"_id": "cart:7"}))
kv.update_one({"_id": "user:1"}, {"$set": {"value": "lee"}}, upsert=True)
print("set  :", kv.find_one({"_id": "user:1"}))
print("vip  :", [d["_id"] for d in kv.find({"tags": "vip"})])
print("total:", [d["_id"] for d in kv.find({"value.total": {"$gte": 30000}})])

# 주문 데이터와 인덱스
orders = client.kvd.orders
orders.insert_many([{"user_id": f"user:{i % 500}", "item": "cable", "price": 7000 + i % 50}
                    for i in range(20000)])
plan = orders.find({"user_id": "user:7"}).explain()["queryPlanner"]["winningPlan"]
plan = plan.get("queryPlan", plan)
print("before index:", plan.get("stage"), plan.get("inputStage", {}).get("stage", ""))
orders.create_index([("user_id", ASCENDING)])
plan = orders.find({"user_id": "user:7"}).explain()["queryPlanner"]["winningPlan"]
plan = plan.get("queryPlan", plan)
print("after index :", plan.get("stage"), plan.get("inputStage", {}).get("stage", ""))
print("user:7 orders:", orders.count_documents({"user_id": "user:7"}))
client.close()
