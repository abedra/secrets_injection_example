# Secrets Management: Transparent Secret Injection

A C++17 example of fetching static database credentials from HashiCorp Vault
using [libvault](https://github.com/abedra/libvault) and connecting to
PostgreSQL. It accompanies the [Transparent Secret Injection article](https://aaronbedra.com/post/injecting_secrets/).

## Run the example

Install Docker with Docker Compose and GNU Make. From the repository root:

```sh
make demo
```

This starts a development Vault and PostgreSQL, waits for both to be healthy,
configures AppRole and the KV v2 secret, builds the application, and runs it.
The expected result is `Connected`.

The application image uses Ubuntu 26.04 LTS, libvault 1.0.0, libpqxx 7.10.7, and
nlohmann/json. CMake downloads the pinned releases of libvault and libpqxx.
The latter includes fixes for a [shutdown crash on Ubuntu 26.04](https://github.com/jtv/libpqxx/issues/1195).
Ubuntu provides libcurl, libpq, and nlohmann/json. The build runs the configuration unit tests.
The application runs as a non-root user.

You can also run the individual steps:

```sh
make up           # Start Vault and PostgreSQL
make vault-setup  # Configure Vault and write AppRole credentials into .env
make run         # Build and run the application
make down        # Stop and remove the Compose containers
```

`make vault` starts just Vault. `make postgres` starts just PostgreSQL.
The `docker/docker-compose.yml` file follows libvault's Compose layout. The
services communicate on their private Compose network, so no host port is
required. To inspect Vault, use `docker compose -f docker/docker-compose.yml
exec vault vault status`. The Vault server is ephemeral, so run `make setup`
after restarting it to generate fresh AppRole credentials. PostgreSQL uses a
named volume; `docker compose -f docker/docker-compose.yml down -v` removes it.

## How secret injection works

`config.json` contains the database settings and references to two keys in
Vault's KV v2 `secret/database` record:

```json
{
  "database": {
    "host": "postgres",
    "port": 5432,
    "database": "postgres",
    "username": "vault:dbuser",
    "password": "vault:dbpass"
  }
}
```

The `vault:` prefix marks a reference. The application loads the configuration,
authenticates with AppRole only if a reference is present, and replaces the
references with values from Vault. Literal values are preserved. A missing
reference, unsuccessful login, unreadable secret, or database connection
failure causes a nonzero exit status without logging credential values.

`vault/setup` uses the CLI in the running Vault container and obtains the
Role ID and Secret ID with the CLI's field selection. The app's policy grants
`read` on `secret/data/database` only. The `.env` file is created with private
permissions and is ignored by Git. The bootstrap script and integration tests
use the development root token. The application uses AppRole credentials.

## Emergency credentials

`config.literal.json` contains the same development database credentials as
literal values. To demonstrate operating independently of Vault, stop Vault
and select the literal configuration explicitly:

```sh
docker compose -f docker/docker-compose.yml stop vault
make run CONFIG_FILE=config.literal.json
```

The program connects without using Vault or requiring AppRole credentials.
A mixed configuration still needs Vault to resolve its remaining references.
A reference that cannot be resolved fails closed. An emergency configuration
in a real system should be securely provisioned and controlled by operators.

This is a disposable local demonstration. The fixed credentials, Vault
provider's development mode, and disabled TLS are suitable for the local
Compose network only. Production systems need proper credential provisioning,
TLS certificate verification, and narrowly scoped database and Vault access.
See the [Vault AppRole documentation](https://developer.hashicorp.com/vault/docs/auth/approle)
and [development server documentation](https://developer.hashicorp.com/vault/docs/concepts/dev-server).

## Development and tests

CMake defines the C++ build and pins the upstream dependencies. The Makefile
provides convenience targets for CMake and Docker Compose. Both examples use
the same build and development workflow.

Use `make test` to build the example, run the C++ configuration tests, and
exercise Vault authentication, missing references, least-privilege policy,
and literal-credential fallback against an isolated Compose project. Test
containers and volumes are cleaned up afterward.

For a local C++ build, install CMake 3.24 or later, a C++17 compiler, pkg-config,
libcurl and PostgreSQL (libpq) development headers, and nlohmann/json. Run:

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The executable is `build/main`. Run the Compose example for network access to
the development Vault and PostgreSQL service names.
