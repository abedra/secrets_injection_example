#include "database_config.h"

#include <cstdlib>
#include <iostream>

void require(bool condition, const char *message) {
  if (!condition) {
    std::cerr << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

template <typename Function> void expectConfigurationError(Function function) {
  try {
    function();
  } catch (const ConfigurationError &) {
    return;
  }
  require(false, "Expected ConfigurationError");
}

int main() {
  DatabaseConfig config{5432, "postgres", "postgres", "vault:dbuser",
                        "vault:dbpass"};
  const std::string response =
      R"({"data":{"data":{"dbuser":"example","dbpass":"vault:literal-secret"}}})";
  require(config.requiresVault(), "References should require Vault");
  const auto resolved = config.withSecrets(response);
  require(resolved.username == "example", "Username should be resolved");
  require(resolved.password == "vault:literal-secret",
          "A resolved value is a literal");
  require(config.username == "vault:dbuser",
          "Resolution should preserve the source configuration");
  require(
      resolved.connectionString().find("password='vault:literal-secret'") !=
          std::string::npos,
      "Resolved values starting with the prefix must reach PostgreSQL intact");

  config.username = "example";
  require(config.requiresVault(), "Mixed credentials should require Vault");
  require(config.withSecrets(response).username == "example",
          "Literal username should be preserved");
  config.password = "a b'\\c";
  require(!config.requiresVault(),
          "Literal credentials should not require Vault");
  require(config.connectionString() ==
              "host='postgres' port=5432 user='example' password='a b\\'\\\\c' "
              "dbname='postgres'",
          "Connection string must escape quotes and backslashes");
  config.password = std::string("a\0b", 3);
  expectConfigurationError([&] { config.connectionString(); });

  config.password = "vault:missing";
  expectConfigurationError([&] { config.withSecrets(response); });
  config.password = "vault:";
  expectConfigurationError([&] { config.withSecrets(response); });
  config.password = "vault:dbpass";
  expectConfigurationError([&] { config.withSecrets("invalid JSON"); });
  expectConfigurationError(
      [&] { config.withSecrets(R"({"data":{"data":[]}})"); });
  expectConfigurationError(
      [&] { config.withSecrets(R"({"data":{"data":{"dbpass":12}}})"); });
  expectConfigurationError([&] {
    nlohmann::json::parse(R"({"port":5432.5})").get<DatabaseConfig>();
  });
  expectConfigurationError([&] {
    nlohmann::json::parse(R"({"port":4294967297})").get<DatabaseConfig>();
  });
  std::cout << "Configuration checks passed\n";
}
