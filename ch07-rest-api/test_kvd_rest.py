"""test_kvd_rest.py: Flask 테스트 클라이언트로 kvd_rest의 API를 확인한다
usage: python -m pytest -q test_kvd_rest.py"""
import pytest
import kvd_rest


@pytest.fixture
def client():
    kvd_rest.store.clear()          # 테스트마다 빈 저장소에서 시작
    return kvd_rest.app.test_client()


def test_put_then_get(client):
    r = client.put("/keys/user:1", json={"value": "kim"})
    assert r.status_code == 201
    r = client.get("/keys/user:1")
    assert r.status_code == 200
    assert r.get_json() == {"key": "user:1", "value": "kim"}


def test_put_twice_is_200(client):
    client.put("/keys/a", json={"value": 1})
    assert client.put("/keys/a", json={"value": 2}).status_code == 200


def test_post_conflict(client):
    assert client.post("/keys", json={"key": "a", "value": 1}).status_code == 201
    assert client.post("/keys", json={"key": "a", "value": 1}).status_code == 409


def test_missing_key_is_404_json(client):
    r = client.get("/keys/nothing")
    assert r.status_code == 404
    assert "error" in r.get_json()


def test_limit_out_of_range(client):
    assert client.get("/keys?limit=0").status_code == 400


def test_post_needs_object_and_value(client):
    for body in (["a"], "text", 1, {"key": "a"}):
        assert client.post("/keys", json=body).status_code == 400


def test_null_value_and_delete(client):
    r = client.post("/keys", json={"key": "a", "value": None})
    assert r.status_code == 201 and r.headers["Location"] == "/keys/a"
    assert client.get("/keys/a").get_json()["value"] is None
    assert client.delete("/keys/a").status_code == 204
    assert client.delete("/keys/a").status_code == 404
    assert client.put("/keys/a", json={"value": None}).status_code == 201
    assert client.delete("/keys/a").status_code == 204


def test_key_and_paging(client):
    assert client.post("/keys", json={"key": "a/b", "value": 1}).status_code == 400
    for key in ("c", "b", "a"):
        assert client.put(f"/keys/{key}", json={"value": 1}).status_code == 201
    page = client.get("/keys?limit=1&offset=1").get_json()
    assert page == {"keys": ["b"], "total": 3, "offset": 1, "limit": 1}
    assert client.get("/keys?limit=abc").get_json()["limit"] == 10
    assert client.get("/keys?offset=abc").get_json()["offset"] == 0
    assert client.get("/keys?offset=-1").status_code == 400
