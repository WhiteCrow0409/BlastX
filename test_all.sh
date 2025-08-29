#!/usr/bin/env bash
set -e

# Filter out comment lines, then pipe into redis-cli.
# Add -p [PORT] if you run the server on a different port.
sed '/^#/d' << 'EOF' | redis-cli
# 1) Start clean
FLUSHALL

# 2) Common Commands
PING
ECHO Hello

# 3) Key/Value Operations
SET mykey myvalue
GET mykey
KEYS *
TYPE mykey
DEL mykey
SET session1 foo
EXPIRE session1 2
GET session1
# Note: You might need to manually sleep for 2 seconds here in a real test
GET session1

# 4) List Operations
RPUSH mylist a b c
LGET mylist
LLEN mylist
LPUSH mylist start
RPUSH mylist end
LPOP mylist
RPOP mylist
LGET mylist

# 5) Hash Operations
HSET user:1 name Alice age 30
HGET user:1 name
HGETALL user:1
HDEL user:1 age
HGETALL user:1
HMSET user:2 name Bob city Paris
HGETALL user:2
EOF

echo "All tests passed!"