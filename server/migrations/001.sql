CREATE TABLE users(id TEXT PRIMARY KEY, name TEXT NOT NULL, discord_id TEXT UNIQUE);
CREATE TABLE sessions(id TEXT PRIMARY KEY,user TEXT REFERENCES users(id),started INTEGER NOT NULL);
CREATE TABLE state(id INTEGER PRIMARY KEY CHECK(id=1),revision INTEGER NOT NULL,body TEXT NOT NULL CHECK(json_valid(body)));
CREATE TABLE audit(id INTEGER PRIMARY KEY,time INTEGER NOT NULL,session TEXT REFERENCES sessions(id),actor TEXT,operation TEXT,entity TEXT,changes TEXT CHECK(json_valid(changes)));
CREATE INDEX by_entity ON audit(entity,time);
PRAGMA user_version=1;