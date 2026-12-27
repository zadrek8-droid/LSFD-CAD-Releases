CREATE TABLE client_diagnostics (
  id INTEGER PRIMARY KEY, time INTEGER NOT NULL, version TEXT NOT NULL,
  code TEXT NOT NULL, severity TEXT NOT NULL, occurrences INTEGER NOT NULL
);
PRAGMA user_version=3;
