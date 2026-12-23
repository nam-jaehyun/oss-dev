"""kvd/app.py: kvd의 Key-Value 저장을 REST API로 제공하는 Flask 서버

  GET    /keys               Key 목록 (limit, offset으로 페이징)
  POST   /keys               {"key": k, "value": v} 새 Key 만들기
  GET    /keys/<k>           값 조회
  PUT    /keys/<k>           {"value": v} 만들기 또는 바꾸기
  DELETE /keys/<k>           삭제

usage: python -m kvd.app [port]   (기본 8000)
"""
import re
import sys
import threading
from flask import Flask, jsonify, request, url_for

app = Flask(__name__)
store = {}                      # key -> value
lock = threading.Lock()         # 개발 서버는 요청마다 Thread를 쓴다


def valid_key(key):
    return isinstance(key, str) and re.fullmatch(r"[A-Za-z0-9:_-]{1,128}", key) is not None


def error(status, message):
    return jsonify(error=message), status


@app.errorhandler(404)
@app.errorhandler(405)
def http_error(e):              # 없는 경로, 허용하지 않는 메서드도 JSON으로
    resp, status = error(e.code, e.name)
    if getattr(e, "valid_methods", None):
        resp.headers["Allow"] = ", ".join(e.valid_methods)
    return resp, status


@app.get("/keys")
def list_keys():
    limit = request.args.get("limit", default=10, type=int)
    offset = request.args.get("offset", default=0, type=int)
    if limit < 1 or limit > 100 or offset < 0:
        return error(400, "limit must be 1..100, offset >= 0")
    with lock:
        keys = sorted(store)
    page = keys[offset:offset + limit]
    return jsonify(total=len(keys), offset=offset, limit=limit, keys=page)


@app.post("/keys")
def create_key():
    body = request.get_json(silent=True)
    if not isinstance(body, dict) or "value" not in body:
        return error(400, "body must contain key and value")
    key, value = body.get("key"), body.get("value")
    if not valid_key(key):
        return error(400, "invalid key")
    with lock:
        if key in store:
            return error(409, f"key '{key}' already exists")
        store[key] = value
    resp = jsonify(key=key, value=value)
    resp.status_code = 201
    resp.headers["Location"] = url_for("get_key", key=key)
    return resp


@app.get("/keys/<key>")
def get_key(key):
    with lock:
        if key not in store:
            return error(404, f"key '{key}' not found")
        return jsonify(key=key, value=store[key])


@app.put("/keys/<key>")
def put_key(key):
    if not valid_key(key):
        return error(400, "invalid key")
    body = request.get_json(silent=True)
    if not isinstance(body, dict) or "value" not in body:
        return error(400, "body must be {\"value\": any}")
    with lock:
        created = key not in store
        store[key] = body["value"]
    return jsonify(key=key, value=body["value"]), 201 if created else 200


@app.delete("/keys/<key>")
def delete_key(key):
    with lock:
        if key not in store:
            return error(404, f"key '{key}' not found")
        del store[key]
    return "", 204


@app.get("/export")
def export_keys():              # 저장된 Key와 값 전체를 한 번에 내려받기
    with lock:
        data = dict(store)
    return jsonify(count=len(data), items=data)


@app.post("/import")
def import_keys():              # {"items": {k: v, ...}}를 한 번에 넣기
    body = request.get_json(silent=True)
    items = body.get("items") if isinstance(body, dict) else None
    if not isinstance(items, dict):
        return error(400, "body must be {\"items\": object}")
    if any(not valid_key(k) for k in items):
        return error(400, "invalid key")
    flag = request.args.get("overwrite", "false")
    if flag not in ("true", "false"):
        return error(400, "overwrite must be true or false")
    overwrite = flag == "true"
    with lock:
        conflicts = [] if overwrite else [k for k in items if k in store]
        if conflicts:
            return error(409, f"{len(conflicts)} keys already exist")
        store.update(items)
    return jsonify(imported=len(items)), 201


if __name__ == "__main__":
    if len(sys.argv) > 2 or (len(sys.argv) == 2 and not re.fullmatch("[0-9]{1,5}", sys.argv[1])):
        sys.exit("usage: python -m kvd.app [port]")
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    if not 1 <= port <= 65535:
        sys.exit("port must be 1..65535")
    app.run(host="127.0.0.1", port=port)
