-- The example only needs to connect, so this role needs no table permissions.
CREATE ROLE example LOGIN PASSWORD 'example-password';
GRANT CONNECT ON DATABASE postgres TO example;
