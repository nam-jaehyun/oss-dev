"""kvd REST API 테스트 (Flask test client, 서버를 띄우지 않는다)"""
import pytest
from kvd.app import app, store


@pytest.fixture
def client():
    store.clear()
    return app.test_client()


def test_put_then_get(client):
    assert client.put("/keys/user:1", json={"value": "kim"}).status_code == 201
    r = client.get("/keys/user:1")
    assert r.status_code == 200 and r.get_json()["value"] == "kim"


def test_put_existing_returns_200(client):
    client.put("/keys/a", json={"value": 1})
    assert client.put("/keys/a", json={"value": 2}).status_code == 200


def test_get_missing_is_404(client):
    assert client.get("/keys/nope").status_code == 404


def test_post_conflict(client):
    assert client.post("/keys", json={"key": "a", "value": 1}).status_code == 201
    assert client.post("/keys", json={"key": "a", "value": 2}).status_code == 409


def test_bad_body_is_400(client):
    assert client.post("/keys", json=[1]).status_code == 400
    assert client.post("/keys", json={"key": "a/b", "value": 1}).status_code == 400
    assert client.put("/keys/a.b", json={"value": 1}).status_code == 400
    assert client.post("/keys", json={"value": 1}).status_code == 400
    assert client.put("/keys/a", json={"v": 1}).status_code == 400


def test_list_paging(client):
    for i in range(5):
        client.put(f"/keys/k{i}", json={"value": i})
    body = client.get("/keys?limit=2&offset=1").get_json()
    assert body["total"] == 5 and body["keys"] == ["k1", "k2"]
    assert client.get("/keys?limit=0").status_code == 400


def test_delete(client):
    assert client.post("/keys", json={"key": "n", "value": None}).status_code == 201
    assert client.delete("/keys/n").status_code == 204
    client.put("/keys/a", json={"value": 1})
    assert client.delete("/keys/a").status_code == 204
    assert client.delete("/keys/a").status_code == 404


def test_unknown_path_is_json_404(client):
    assert client.patch("/keys/a").status_code == 405
    r = client.get("/nothing")
    assert r.status_code == 404 and "error" in r.get_json()
