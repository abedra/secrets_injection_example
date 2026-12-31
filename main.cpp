#include "VaultClient.h"
#include "database_config.h"

#include <cstdlib>
#include <iostream>
#include <pqxx/pqxx>

Vault::Client getVaultClient() {
  const char *roleId = std::getenv("APPROLE_ROLE_ID");
  const char *secretId = std::getenv("APPROLE_SECRET_ID");

  if (!roleId || !*roleId || !secretId || !*secretId) {
    throw ConfigurationError(
        "APPROLE_ROLE_ID and APPROLE_SECRET_ID must both be set");
  }

  // The Compose demonstration uses a development server on a private network.
  // A production deployment should use TLS and verify the server certificate.
  auto config = Vault::ConfigBuilder()
                    .withHost(Vault::Host{"vault"})
                    .withTlsEnabled(false)
                    .build();

  return Vault::Client{
      config,
      Vault::AppRoleStrategy{Vault::RoleId{roleId}, Vault::SecretId{secretId}}};
}

int main(int argc, char *argv[]) {
  if (argc > 2) {
    std::cerr << "Usage: main [config.json]\n";
    return EXIT_FAILURE;
  }

  try {
    auto databaseConfig =
        getDatabaseConfiguration(argc == 2 ? argv[1] : "config.json");

    if (databaseConfig.requiresVault()) {
      auto vaultClient = getVaultClient();
      if (!vaultClient.is_authenticated()) {
        throw ConfigurationError("Unable to authenticate to Vault");
      }

      Vault::KeyValue kv{vaultClient, Vault::SecretMount{"secret"},
                         Vault::KeyValue::Version::v2};
      const auto response = kv.read(Vault::Path{"database"});
      if (!response) {
        throw ConfigurationError("Unable to read database secrets from Vault");
      }
      databaseConfig = databaseConfig.withSecrets(*response);
    }

    pqxx::connection databaseConnection{databaseConfig.connectionString()};
    if (!databaseConnection.is_open()) {
      std::cerr << "Could not connect to PostgreSQL\n";
      return EXIT_FAILURE;
    }
    std::cout << "Connected\n";
    return EXIT_SUCCESS;
  } catch (const ConfigurationError &error) {
    std::cerr << error.what() << '\n';
  } catch (const pqxx::failure &) {
    std::cerr << "Could not connect to PostgreSQL\n";
  } catch (const std::exception &) {
    std::cerr << "Unexpected error while connecting\n";
  }
  return EXIT_FAILURE;
}
