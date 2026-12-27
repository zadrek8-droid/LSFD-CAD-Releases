CREATE TABLE incident_numbers(call_id TEXT PRIMARY KEY, n INTEGER NOT NULL UNIQUE CHECK(n BETWEEN 0 AND 999999));
CREATE TABLE incident_counter(id INTEGER PRIMARY KEY CHECK(id=1), high INTEGER NOT NULL CHECK(high BETWEEN 0 AND 999999));
INSERT INTO incident_counter VALUES(1,0);
CREATE TRIGGER advance_number AFTER INSERT ON incident_numbers BEGIN
 UPDATE incident_counter SET high=max(high,new.n) WHERE id=1;
END;
PRAGMA user_version=2;
