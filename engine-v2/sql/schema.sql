DROP TABLE IF EXISTS source_data, processed_data;
CREATE TABLE source_data (
    id         INT PRIMARY KEY,
    name       TEXT NOT NULL,
    department TEXT NOT NULL,
    salary     NUMERIC(12,2) NOT NULL,
    bonus      NUMERIC(12,2) NOT NULL,
    join_date  DATE NOT NULL
);
CREATE TABLE processed_data (
    id                 INT PRIMARY KEY,
    name               TEXT NOT NULL,
    department         TEXT NOT NULL,
    total_compensation NUMERIC(12,2) NOT NULL,
    experience_years   INT NOT NULL,
    salary_category    TEXT NOT NULL
);
