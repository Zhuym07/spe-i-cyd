CREATE TABLE IF NOT EXISTS activity (
  day INTEGER NOT NULL,
  device TEXT NOT NULL,
  version TEXT NOT NULL,
  panel INTEGER NOT NULL,
  PRIMARY KEY (day, device)
) WITHOUT ROWID;

CREATE VIEW IF NOT EXISTS daily_active AS
SELECT date(day * 86400, 'unixepoch') AS beijing_date, count(*) AS devices
FROM activity GROUP BY day;

CREATE VIEW IF NOT EXISTS latest_devices AS
SELECT version, panel, count(*) AS devices FROM (
  SELECT version, panel, row_number() OVER (PARTITION BY device ORDER BY day DESC) AS position
  FROM activity WHERE day >= (unixepoch()+28800)/86400 - 29
) WHERE position = 1 GROUP BY version, panel;
