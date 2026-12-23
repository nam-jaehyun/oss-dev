"""client.py: requests로 kvd_rest를 호출하는 예
usage: python client.py [base_url]   (기본 http://127.0.0.1:8000)"""
import sys
import requests

base = sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:8000"

if base not in ("http://127.0.0.1:8000", "http://127.0.0.1:8001") or len(sys.argv) > 2:
    sys.exit("use the local practice server on port 8000 or 8001")

r = requests.put(f"{base}/keys/user:1", json={"value": "kim"}, timeout=5)
r.raise_for_status()
print("PUT   ", r.status_code, r.json())
r = requests.get(f"{base}/keys/user:1", timeout=5)
r.raise_for_status()
print("GET   ", r.status_code, r.json()["value"])
r = requests.delete(f"{base}/keys/user:1", timeout=5)
print("DELETE", r.status_code)
r = requests.get(f"{base}/keys/user:1", timeout=5)
print("GET   ", r.status_code, r.json())
