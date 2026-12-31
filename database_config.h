#pragma once

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>

class ConfigurationError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

struct DatabaseConfig {
  int port{};
  std::string host;
  std::string database;
  std::string username;
  std::string password;

  bool requiresVault() const {
    return isReference(username) || isReference(password);
  }

  DatabaseConfig withSecrets(const std::string &response) const {
    try {
      const auto document = nlohmann::json::parse(response);
      const auto &secrets = document.at("data").at("data");
      if (!secrets.is_object()) {
        throw ConfigurationError("Invalid Vault KV v2 response");
      }

      DatabaseConfig resolved = *this;
      resolved.username = resolve(username, secrets, "username");
      resolved.password = resolve(password, secrets, "password");
      if (resolved.username.empty()) {
        throw ConfigurationError(
            "Unable to resolve database username from Vault");
      }
      return resolved;
    } catch (const nlohmann::json::exception &) {
      throw ConfigurationError("Invalid Vault KV v2 response");
    }
  }

  std::string connectionString() const {
    return "host=" + quote(host) + " port=" + std::to_string(port) +
           " user=" + quote(username) + " password=" + quote(password) +
           " dbname=" + quote(database);
  }

private:
  static constexpr std::string_view prefix = "vault:";

  static bool isReference(const std::string &value) {
    return value.compare(0, prefix.size(), prefix) == 0;
  }

  static std::string resolve(const std::string &value,
                             const nlohmann::json &secrets,
                             const std::string &field) {
    if (!isReference(value)) {
      return value;
    }
    const auto key = value.substr(prefix.size());
    const auto secret = secrets.find(key);
    if (key.empty() || secret == secrets.end() || !secret->is_string()) {
      throw ConfigurationError("Unable to resolve database " + field +
                               " from Vault");
    }
    return secret->get<std::string>();
  }

  // libpq keyword/value connection strings use single quotes, with a backslash
  // before any literal quote or backslash within a value.
  static std::string quote(const std::string &value) {
    std::string quoted{"'"};
    for (char character : value) {
      if (character == '\0') {
        throw ConfigurationError("Invalid NUL byte in database configuration");
      }
      if (character == '\'' || character == '\\') {
        quoted += '\\';
      }
      quoted += character;
    }
    return quoted + "'";
  }
};

inline void from_json(const nlohmann::json &json, DatabaseConfig &config) {
  const auto &port = json.at("port");
  if (!port.is_number_integer() || port < 1 || port > 65535) {
    throw ConfigurationError("Invalid database port");
  }
  port.get_to(config.port);
  json.at("host").get_to(config.host);
  json.at("database").get_to(config.database);
  json.at("username").get_to(config.username);
  json.at("password").get_to(config.password);
}

inline DatabaseConfig
getDatabaseConfiguration(const std::filesystem::path &path) {
  std::ifstream input(path);
  if (!input) {
    throw ConfigurationError("Unable to open database configuration");
  }
  try {
    auto config =
        nlohmann::json::parse(input).at("database").get<DatabaseConfig>();
    if (config.host.empty() || config.database.empty() ||
        config.username.empty()) {
      throw ConfigurationError("Invalid database configuration");
    }
    return config;
  } catch (const nlohmann::json::exception &) {
    throw ConfigurationError("Invalid database configuration");
  }
}
