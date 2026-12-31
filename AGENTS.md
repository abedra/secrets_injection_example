# Secrets injection example agent guidelines

## Project context

- This C++17 demonstration accompanies the Transparent Secret Injection blog
  post. Keep the example small and preserve its educational focus.
- `main.cpp` authenticates to Vault with AppRole when needed and tests a
  PostgreSQL connection. `database_config.h` loads JSON, resolves references,
  and produces safely escaped PostgreSQL connection strings.
- CMake links pinned libvault and libpqxx releases, and nlohmann/json. The
  Ubuntu 26.04 LTS Dockerfile runs CTest before producing a non-root image.
- `docker/docker-compose.yml`, `vault/setup`, and `Makefile` provide the
  local workflow. Keep `make demo`, `make run`, `make vault`, and `make test`
  consistent with the README and the blog's runnable example.

## Development guidelines

- Preserve the distinction between literal credentials and `vault:` references.
  Literal-only configurations must work without Vault or AppRole credentials.
  Unresolved references must fail with a nonzero exit status.
- Keep AppRole strategy ownership valid for the lifetime of the Vault client.
  Use the official Vault KV v2 and AppRole interfaces and scope the application
  policy to the single read endpoint it needs.
- Avoid logging or committing actual credentials, tokens, or generated `.env`
  files. The Compose services are disposable, use known demonstration-only
  credentials, and communicate on an isolated network. Do not run the example
  against a production Vault.
- Escape PostgreSQL connection string parameters and preserve special characters
  in secrets. Follow the existing C++ formatting and favor focused changes.
- When changing behavior, update the relevant tests and README. Keep the article
  snippets aligned with the repository when updating the article.
- Commit, push, or publish only when requested.

## Verification

Run `make test` before completing application, dependency, or environment
changes. It builds and tests the example against an isolated Compose project,
including successful injection, literal-only fallback, and failure cases.
The Docker build runs the C++ unit tests. For local-only configuration tests,
run `cmake -S . -B build`, `cmake --build build --parallel`, and
`ctest --test-dir build --output-on-failure` with the required development
packages installed. Review `git diff --check` and report any test limitations.

Dependabot tracks GitHub Actions, Docker, and Compose image releases. Review
the pinned libvault and libpqxx releases and system-provided libraries separately when
updating dependencies. Keep the shared guidance here and tool-specific
instruction files focused on referencing it.
