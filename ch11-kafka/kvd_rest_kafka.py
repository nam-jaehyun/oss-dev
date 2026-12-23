"""kvd_rest_kafka.py: kvd REST 서버가 값이 바뀔 때마다 Kafka에 이벤트를 발행한다
  PUT    /keys/<k>   {"value": v}  → SET 이벤트
  DELETE /keys/<k>                 → DEL 이벤트
  GET    /keys/<k>
usage: python kvd_rest_kafka.py [port]   (기본 8000)"""
import json, sys, threading
from flask import Flask, jsonify, request
from kafka import KafkaProducer
from kafka.errors import KafkaError

app = Flask(__name__)
store, lock = {}, threading.Lock()
producer = KafkaProducer(bootstrap_servers="127.0.0.1:9092",
                         key_serializer=lambda k: k.encode(),
                         value_serializer=lambda v: json.dumps(v).encode(), acks="all", max_block_ms=5000)

def publish(op, key, value=None):
    producer.send("kvd-events", key=key, value={"op": op, "key": key, "value": value}).get(timeout=10)

@app.errorhandler(KafkaError)
def kafka_failure(error):
    return jsonify(error="event not confirmed; verify store and log before retry"), 503

@app.get("/keys/<key>")
def get_key(key):
    with lock:
        if key not in store:
            return jsonify(error=f"key '{key}' not found"), 404
        return jsonify(key=key, value=store[key])

@app.put("/keys/<key>")
def put_key(key):
    body = request.get_json(silent=True)
    if not isinstance(body, dict) or "value" not in body:
        return jsonify(error='body must be {"value": any}'), 400
    with lock:
        created = key not in store
        store[key] = body["value"]
        publish("SET", key, body["value"])  # 원자적이지 않은 두 작업. 운영 DB에서는 Outbox 등을 검토한다.
    return jsonify(key=key, value=body["value"]), 201 if created else 200

@app.delete("/keys/<key>")
def delete_key(key):
    with lock:
        if key not in store:
            return jsonify(error=f"key '{key}' not found"), 404
        del store[key]
        publish("DEL", key)
    return "", 204

if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    app.run(host="127.0.0.1", port=port)
