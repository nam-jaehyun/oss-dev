-- schema.sql: kvd 저장 테이블과 실습용 주문, 계좌 테이블

CREATE TABLE kv (
  k          VARCHAR(255) COLLATE utf8mb4_0900_bin PRIMARY KEY,
  v          TEXT NOT NULL,
  updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE orders (
  id      INT AUTO_INCREMENT PRIMARY KEY,
  user_id VARCHAR(20) COLLATE utf8mb4_0900_bin NOT NULL,
  item    VARCHAR(50) NOT NULL,
  price   INT NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO orders (user_id, item, price) VALUES
  ('user:1', 'keyboard', 42000), ('user:2', 'mouse', 18000),
  ('user:1', 'monitor', 189000), ('user:3', 'cable', 7000),
  ('user:2', 'webcam', 55000), ('user:1', 'cable', 7000);

CREATE TABLE accounts (
  user_id VARCHAR(20) COLLATE utf8mb4_0900_bin PRIMARY KEY,
  points  INT NOT NULL CHECK (points >= 0)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO accounts VALUES ('user:1', 10000), ('user:2', 5000);
