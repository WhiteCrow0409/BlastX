#include "../include/BlastXDatabase.h"

#include <fstream>
#include <sstream>
#include <algorithm>
#include <iterator>

// Singleton accessor
BlastXDatabase &BlastXDatabase::getInstance()
{
    static BlastXDatabase instance;
    return instance;
}

// Common Commands
bool BlastXDatabase::flushAll()
{
    std::lock_guard<std::mutex> lock(db_mutex);
    kv_store.clear();
    list_store.clear();
    hash_store.clear();
    expiry_map.clear();
    return true;
}

// Key/Value Operations
void BlastXDatabase::set(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    kv_store[key] = value;
}

bool BlastXDatabase::get(const std::string &key, std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    purgeExpired();
    auto it = kv_store.find(key);
    if (it != kv_store.end())
    {
        value = it->second;
        return true;
    }
    return false;
}

std::vector<std::string> BlastXDatabase::keys()
{
    std::lock_guard<std::mutex> lock(db_mutex);
    purgeExpired();
    std::vector<std::string> result;
    for (const auto &pair : kv_store)
    {
        result.push_back(pair.first);
    }
    for (const auto &pair : list_store)
    {
        result.push_back(pair.first);
    }
    for (const auto &pair : hash_store)
    {
        result.push_back(pair.first);
    }
    return result;
}

std::string BlastXDatabase::type(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    purgeExpired();
    if (kv_store.count(key))
        return "string";
    if (list_store.count(key))
        return "list";
    if (hash_store.count(key))
        return "hash";
    return "none";
}

bool BlastXDatabase::del(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    purgeExpired();
    bool erased = false;
    erased |= kv_store.erase(key) > 0;
    erased |= list_store.erase(key) > 0;
    erased |= hash_store.erase(key) > 0;
    expiry_map.erase(key);
    return erased;
}

bool BlastXDatabase::expire(const std::string &key, int seconds)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    purgeExpired();
    if (!kv_store.count(key) && !list_store.count(key) && !hash_store.count(key))
    {
        return false;
    }
    expiry_map[key] = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    return true;
}

void BlastXDatabase::purgeExpired()
{
    auto now = std::chrono::steady_clock::now();
    for (auto it = expiry_map.begin(); it != expiry_map.end();)
    {
        if (now > it->second)
        {
            kv_store.erase(it->first);
            list_store.erase(it->first);
            hash_store.erase(it->first);
            it = expiry_map.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

bool BlastXDatabase::rename(const std::string &oldKey, const std::string &newKey)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    purgeExpired();
    bool found = false;

    if (auto it = kv_store.find(oldKey); it != kv_store.end())
    {
        kv_store[newKey] = std::move(it->second);
        kv_store.erase(it);
        found = true;
    }
    if (auto it = list_store.find(oldKey); it != list_store.end())
    {
        list_store[newKey] = std::move(it->second);
        list_store.erase(it);
        found = true;
    }
    if (auto it = hash_store.find(oldKey); it != hash_store.end())
    {
        hash_store[newKey] = std::move(it->second);
        hash_store.erase(it);
        found = true;
    }

    if (auto it = expiry_map.find(oldKey); it != expiry_map.end())
    {
        expiry_map[newKey] = std::move(it->second);
        expiry_map.erase(it);
    }
    return found;
}

// List Opreations
std::vector<std::string> BlastXDatabase::lget(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    if (auto it = list_store.find(key); it != list_store.end())
    {
        return it->second;
    }
    return {};
}

size_t BlastXDatabase::llen(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    if (auto it = list_store.find(key); it != list_store.end())
    {
        return it->second.size();
    }
    return 0;
}

void BlastXDatabase::lpush(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    list_store[key].insert(list_store[key].begin(), value);
}

void BlastXDatabase::rpush(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    list_store[key].push_back(value);
}

bool BlastXDatabase::lpop(const std::string &key, std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = list_store.find(key);
    if (it != list_store.end() && !it->second.empty())
    {
        value = it->second.front();
        it->second.erase(it->second.begin());
        return true;
    }
    return false;
}

bool BlastXDatabase::rpop(const std::string &key, std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = list_store.find(key);
    if (it != list_store.end() && !it->second.empty())
    {
        value = it->second.back();
        it->second.pop_back();
        return true;
    }
    return false;
}

int BlastXDatabase::lrem(const std::string &key, int count, const std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = list_store.find(key);
    if (it == list_store.end())
        return 0;

    auto &lst = it->second;
    int original_size = lst.size();

    if (count == 0)
    {
        lst.erase(std::remove(lst.begin(), lst.end(), value), lst.end());
    }
    else if (count > 0)
    {
        auto it_start = lst.begin();
        int removed_count = 0;
        while (it_start != lst.end() && removed_count < count)
        {
            if (*it_start == value)
            {
                it_start = lst.erase(it_start);
                removed_count++;
            }
            else
            {
                ++it_start;
            }
        }
    }
    else
    { // count < 0
        auto it_start = lst.rbegin();
        int removed_count = 0;
        int limit = -count;
        while (it_start != lst.rend() && removed_count < limit)
        {
            if (*it_start == value)
            {
                auto fwd_it = it_start.base();
                --fwd_it;
                lst.erase(fwd_it);
                it_start = std::reverse_iterator(lst.end()); // Restart scan
                removed_count++;
            }
            else
            {
                ++it_start;
            }
        }
    }
    return original_size - lst.size();
}

bool BlastXDatabase::lindex(const std::string &key, int index, std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = list_store.find(key);
    if (it == list_store.end())
        return false;

    auto &lst = it->second;
    if (index < 0)
        index += lst.size();

    if (index >= 0 && static_cast<size_t>(index) < lst.size())
    {
        value = lst[index];
        return true;
    }
    return false;
}

bool BlastXDatabase::lset(const std::string &key, int index, const std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = list_store.find(key);
    if (it == list_store.end())
        return false;

    auto &lst = it->second;
    if (index < 0)
        index += lst.size();

    if (index >= 0 && static_cast<size_t>(index) < lst.size())
    {
        lst[index] = value;
        return true;
    }
    return false;
}

// Hash Operations
bool BlastXDatabase::hset(const std::string &key, const std::string &field, const std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    hash_store[key][field] = value;
    return true;
}

bool BlastXDatabase::hget(const std::string &key, const std::string &field, std::string &value)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = hash_store.find(key);
    if (it != hash_store.end())
    {
        auto field_it = it->second.find(field);
        if (field_it != it->second.end())
        {
            value = field_it->second;
            return true;
        }
    }
    return false;
}

bool BlastXDatabase::hexists(const std::string &key, const std::string &field)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = hash_store.find(key);
    if (it != hash_store.end())
    {
        return it->second.count(field) > 0;
    }
    return false;
}

bool BlastXDatabase::hdel(const std::string &key, const std::string &field)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    auto it = hash_store.find(key);
    if (it != hash_store.end())
    {
        return it->second.erase(field) > 0;
    }
    return false;
}

std::unordered_map<std::string, std::string> BlastXDatabase::hgetall(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    if (auto it = hash_store.find(key); it != hash_store.end())
    {
        return it->second;
    }
    return {};
}

std::vector<std::string> BlastXDatabase::hkeys(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    std::vector<std::string> fields;
    if (auto it = hash_store.find(key); it != hash_store.end())
    {
        fields.reserve(it->second.size());
        for (const auto &pair : it->second)
            fields.push_back(pair.first);
    }
    return fields;
}

std::vector<std::string> BlastXDatabase::hvals(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    std::vector<std::string> values;
    if (auto it = hash_store.find(key); it != hash_store.end())
    {
        values.reserve(it->second.size());
        for (const auto &pair : it->second)
            values.push_back(pair.second);
    }
    return values;
}

size_t BlastXDatabase::hlen(const std::string &key)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    if (auto it = hash_store.find(key); it != hash_store.end())
    {
        return it->second.size();
    }
    return 0;
}

bool BlastXDatabase::hmset(const std::string &key, const std::vector<std::pair<std::string, std::string>> &fieldValues)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    for (const auto &pair : fieldValues)
    {
        hash_store[key][pair.first] = pair.second;
    }
    return true;
}

// Simplified text-based persistence
bool BlastXDatabase::dump(const std::string &filename)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    std::ofstream ofs(filename, std::ios::trunc);
    if (!ofs)
        return false;

    for (const auto &kv : kv_store)
    {
        ofs << "K " << kv.first << " " << kv.second << "\n";
    }
    for (const auto &kv : list_store)
    {
        ofs << "L " << kv.first;
        for (const auto &item : kv.second)
        {
            ofs << " " << item.size() << " " << item;
        }
        ofs << "\n";
    }
    for (const auto &kv : hash_store)
    {
        ofs << "H " << kv.first;
        for (const auto &field_val : kv.second)
        {
            ofs << " " << field_val.first.size() << " " << field_val.first
                << " " << field_val.second.size() << " " << field_val.second;
        }
        ofs << "\n";
    }
    return true;
}

bool BlastXDatabase::load(const std::string &filename)
{
    std::lock_guard<std::mutex> lock(db_mutex);
    std::ifstream ifs(filename);
    if (!ifs)
        return false;

    flushAll();
    std::string line;
    while (std::getline(ifs, line))
    {
        std::istringstream iss(line);
        char type;
        std::string key;
        iss >> type >> key;

        if (type == 'K')
        {
            std::string value;
            std::getline(iss, value);
            // remove leading space
            if (!value.empty() && value[0] == ' ')
            {
                value = value.substr(1);
            }
            kv_store[key] = value;
        }
        else if (type == 'L')
        {
            size_t len;
            while (iss >> len)
            {
                std::string val(len, '\0');
                iss.ignore(); // space
                iss.read(&val[0], len);
                list_store[key].push_back(val);
            }
        }
        else if (type == 'H')
        {
            size_t key_len, val_len;
            while (iss >> key_len)
            {
                std::string field(key_len, '\0');
                iss.ignore(); // space
                iss.read(&field[0], key_len);

                iss >> val_len;
                std::string value(val_len, '\0');
                iss.ignore(); // space
                iss.read(&value[0], val_len);
                hash_store[key][field] = value;
            }
        }
    }
    return true;
}