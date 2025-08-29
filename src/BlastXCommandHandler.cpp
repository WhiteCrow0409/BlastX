#include "../include/BlastXCommandHandler.h"
#include "../include/BlastXDatabase.h"

#include <vector>
#include <sstream>
#include <algorithm>
#include <exception>
#include <iostream>

// RESP parser
std::vector<std::string> parseRespCommand(const std::string &input)
{
    std::vector<std::string> tokens;
    if (input.empty())
        return tokens;

    // Fallback for simple inline commands (like from redis-cli)
    if (input[0] != '*')
    {
        std::istringstream iss(input);
        std::string token;
        while (iss >> token)
        {
            if (!token.empty() && token.front() == '"') token.erase(0, 1);
            if (!token.empty() && token.back() == '"') token.pop_back();
            tokens.push_back(token);
        }
        return tokens;
    }

    size_t pos = 0;
    if (input[pos] != '*')
        return tokens;
    pos++;

    size_t crlf = input.find("\r\n", pos);
    if (crlf == std::string::npos)
        return tokens;

    int numElements = std::stoi(input.substr(pos, crlf - pos));
    pos = crlf + 2;

    for (int i = 0; i < numElements; i++)
    {
        if (pos >= input.size() || input[pos] != '$')
            break;
        pos++;

        crlf = input.find("\r\n", pos);
        if (crlf == std::string::npos)
            break;
        int len = std::stoi(input.substr(pos, crlf - pos));
        pos = crlf + 2;

        if (pos + len > input.size())
            break;
        tokens.push_back(input.substr(pos, len));
        pos += len + 2;
    }
    return tokens;
}

// --- Command Handlers ---

// Common
static std::string handlePing(const std::vector<std::string> &) {
    return "+PONG\r\n";
}
static std::string handleEcho(const std::vector<std::string> &tokens) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'echo' command\r\n";
    return "$" + std::to_string(tokens[1].size()) + "\r\n" + tokens[1] + "\r\n";
}
static std::string handleFlushAll(BlastXDatabase &db) {
    db.flushAll();
    return "+OK\r\n";
}

// Key-Value
static std::string handleSet(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'set' command\r\n";
    db.set(tokens[1], tokens[2]);
    return "+OK\r\n";
}
static std::string handleGet(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'get' command\r\n";
    std::string value;
    if (db.get(tokens[1], value)) return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
    return "$-1\r\n";
}
static std::string handleKeys(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    auto allKeys = db.keys();
    std::ostringstream oss;
    oss << "*" << allKeys.size() << "\r\n";
    for (const auto &key : allKeys) oss << "$" << key.size() << "\r\n" << key << "\r\n";
    return oss.str();
}
static std::string handleType(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'type' command\r\n";
    return "+" + db.type(tokens[1]) + "\r\n";
}
static std::string handleDel(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'del' command\r\n";
    int count = 0;
    for (size_t i = 1; i < tokens.size(); ++i) if (db.del(tokens[i])) count++;
    return ":" + std::to_string(count) + "\r\n";
}
static std::string handleExpire(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'expire' command\r\n";
    try {
        int seconds = std::stoi(tokens[2]);
        return ":" + std::to_string(db.expire(tokens[1], seconds) ? 1 : 0) + "\r\n";
    } catch (const std::exception &) {
        return "-ERR value is not an integer or out of range\r\n";
    }
}
static std::string handleRename(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'rename' command\r\n";
    if (db.rename(tokens[1], tokens[2])) return "+OK\r\n";
    return "-ERR no such key\r\n";
}

// Lists
static std::string handleLget(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'lget' command\r\n";
    auto elems = db.lget(tokens[1]);
    std::ostringstream oss;
    oss << "*" << elems.size() << "\r\n";
    for (const auto &e : elems) oss << "$" << e.size() << "\r\n" << e << "\r\n";
    return oss.str();
}
static std::string handleLlen(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'llen' command\r\n";
    return ":" + std::to_string(db.llen(tokens[1])) + "\r\n";
}
static std::string handleLpush(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'lpush' command\r\n";
    for (size_t i = 2; i < tokens.size(); ++i) db.lpush(tokens[1], tokens[i]);
    return ":" + std::to_string(db.llen(tokens[1])) + "\r\n";
}
static std::string handleRpush(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'rpush' command\r\n";
    for (size_t i = 2; i < tokens.size(); ++i) db.rpush(tokens[1], tokens[i]);
    return ":" + std::to_string(db.llen(tokens[1])) + "\r\n";
}
static std::string handleLpop(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'lpop' command\r\n";
    std::string value;
    if (db.lpop(tokens[1], value)) return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
    return "$-1\r\n";
}
static std::string handleRpop(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'rpop' command\r\n";
    std::string value;
    if (db.rpop(tokens[1], value)) return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
    return "$-1\r\n";
}
static std::string handleLrem(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 4) return "-ERR wrong number of arguments for 'lrem' command\r\n";
    try {
        int count = std::stoi(tokens[2]);
        return ":" + std::to_string(db.lrem(tokens[1], count, tokens[3])) + "\r\n";
    } catch (const std::exception &) {
        return "-ERR value is not an integer or out of range\r\n";
    }
}
static std::string handleLindex(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'lindex' command\r\n";
    try {
        int index = std::stoi(tokens[2]);
        std::string value;
        if (db.lindex(tokens[1], index, value)) return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
        return "$-1\r\n";
    } catch (const std::exception &) {
        return "-ERR value is not an integer or out of range\r\n";
    }
}
static std::string handleLset(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 4) return "-ERR wrong number of arguments for 'lset' command\r\n";
    try {
        int index = std::stoi(tokens[2]);
        if (db.lset(tokens[1], index, tokens[3])) return "+OK\r\n";
        return "-ERR index out of range\r\n";
    } catch (const std::exception &) {
        return "-ERR value is not an integer or out of range\r\n";
    }
}

// Hashes
static std::string handleHset(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 4 || tokens.size() % 2 != 0) return "-ERR wrong number of arguments for 'hset' command\r\n";
    int created = 0;
    for (size_t i = 2; i < tokens.size(); i += 2) {
        if (db.hset(tokens[1], tokens[i], tokens[i+1])) created++;
    }
    return ":" + std::to_string(created) + "\r\n";
}
static std::string handleHget(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'hget' command\r\n";
    std::string value;
    if (db.hget(tokens[1], tokens[2], value)) return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
    return "$-1\r\n";
}
static std::string handleHexists(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'hexists' command\r\n";
    return ":" + std::to_string(db.hexists(tokens[1], tokens[2]) ? 1 : 0) + "\r\n";
}
static std::string handleHdel(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 3) return "-ERR wrong number of arguments for 'hdel' command\r\n";
    int deleted = 0;
    for (size_t i = 2; i < tokens.size(); ++i) if (db.hdel(tokens[1], tokens[i])) deleted++;
    return ":" + std::to_string(deleted) + "\r\n";
}
static std::string handleHlen(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'hlen' command\r\n";
    return ":" + std::to_string(db.hlen(tokens[1])) + "\r\n";
}
static std::string handleHkeys(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'hkeys' command\r\n";
    auto keys = db.hkeys(tokens[1]);
    std::ostringstream oss;
    oss << "*" << keys.size() << "\r\n";
    for (const auto &k : keys) oss << "$" << k.size() << "\r\n" << k << "\r\n";
    return oss.str();
}
static std::string handleHvals(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'hvals' command\r\n";
    auto vals = db.hvals(tokens[1]);
    std::ostringstream oss;
    oss << "*" << vals.size() << "\r\n";
    for (const auto &v : vals) oss << "$" << v.size() << "\r\n" << v << "\r\n";
    return oss.str();
}
static std::string handleHgetall(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 2) return "-ERR wrong number of arguments for 'hgetall' command\r\n";
    auto all = db.hgetall(tokens[1]);
    std::ostringstream oss;
    oss << "*" << all.size() * 2 << "\r\n";
    for (const auto &p : all) {
        oss << "$" << p.first.size() << "\r\n" << p.first << "\r\n";
        oss << "$" << p.second.size() << "\r\n" << p.second << "\r\n";
    }
    return oss.str();
}
static std::string handleHmset(const std::vector<std::string> &tokens, BlastXDatabase &db) {
    if (tokens.size() < 4 || tokens.size() % 2 != 0) return "-ERR wrong number of arguments for 'hmset' command\r\n";
    std::vector<std::pair<std::string, std::string>> pairs;
    for (size_t i = 2; i < tokens.size(); i += 2) pairs.emplace_back(tokens[i], tokens[i+1]);
    db.hmset(tokens[1], pairs);
    return "+OK\r\n";
}

// --- Main Command Processor ---

BlastXCommandHandler::BlastXCommandHandler() {}

std::string BlastXCommandHandler::processCommand(const std::string &commandLine)
{
    auto tokens = parseRespCommand(commandLine);
    if (tokens.empty())
        return ""; // No response for empty command

    std::string cmd = tokens[0];
    std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::toupper);
    BlastXDatabase &db = BlastXDatabase::getInstance();

    // Common Commands
    if (cmd == "PING") return handlePing(tokens);
    else if (cmd == "ECHO") return handleEcho(tokens);
    else if (cmd == "FLUSHALL") return handleFlushAll(db);
    
    // Key-Value Operations
    else if (cmd == "SET") return handleSet(tokens, db);
    else if (cmd == "GET") return handleGet(tokens, db);
    else if (cmd == "KEYS") return handleKeys(tokens, db);
    else if (cmd == "TYPE") return handleType(tokens, db);
    else if (cmd == "DEL" || cmd == "UNLINK") return handleDel(tokens, db);
    else if (cmd == "EXPIRE") return handleExpire(tokens, db);
    else if (cmd == "RENAME") return handleRename(tokens, db);
    
    // List Operations
    else if (cmd == "LGET") return handleLget(tokens, db);
    else if (cmd == "LLEN") return handleLlen(tokens, db);
    else if (cmd == "LPUSH") return handleLpush(tokens, db);
    else if (cmd == "RPUSH") return handleRpush(tokens, db);
    else if (cmd == "LPOP") return handleLpop(tokens, db);
    else if (cmd == "RPOP") return handleRpop(tokens, db);
    else if (cmd == "LREM") return handleLrem(tokens, db);
    else if (cmd == "LINDEX") return handleLindex(tokens, db);
    else if (cmd == "LSET") return handleLset(tokens, db);
    
    // Hash Operations
    else if (cmd == "HSET") return handleHset(tokens, db);
    else if (cmd == "HGET") return handleHget(tokens, db);
    else if (cmd == "HEXISTS") return handleHexists(tokens, db);
    else if (cmd == "HDEL") return handleHdel(tokens, db);
    else if (cmd == "HLEN") return handleHlen(tokens, db);
    else if (cmd == "HKEYS") return handleHkeys(tokens, db);
    else if (cmd == "HVALS") return handleHvals(tokens, db);
    else if (cmd == "HGETALL") return handleHgetall(tokens, db);
    else if (cmd == "HMSET") return handleHmset(tokens, db);

    // Default error for any other command
    else return "-ERR unknown command `" + tokens[0] + "`\r\n";
}