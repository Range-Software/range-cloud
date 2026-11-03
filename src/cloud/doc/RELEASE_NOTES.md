## Version 1.2.0

### Requirements

- Qt 6.12 is now the minimum required version (CMake 3.25 minimum); CI builds with Qt 6.12.0

### Improvements

#### Performance

- Each HTTP server handles up to 64 requests at the same time in its own thread pool. Previously all requests shared a few threads with the internal services, so a handful of slow requests could stall the whole server
- File listing, file information and download requests are served by up to 4 threads in parallel instead of queuing behind each other; uploads and other changes still run one at a time
- AI queries run on up to 8 long-lived agents that keep their connection to the AI service open; further queries wait for a free agent
- A query on a file already uploaded to the Anthropic file store makes no extra request to the Files API
- Outgoing HTTP requests (AI service, Anthropic Files API) re-use open connections and no longer add up to a second of delay each
- Upload quota checks no longer scan the whole file index
- `users.json` is written only when users, groups or tokens actually change
- Expired authentication tokens are removed at start-up and then every hour
- Writing the file index and the users file is logged at debug level instead of info, so there are fewer log lines per request

#### Resource limits

- New configuration settings `maxConnections` (default 1000) and `maxConnectionsPerHost` (default 20) limit simultaneous connections to the HTTP servers
- `maxBodySize`, `maxConnections` and `maxConnectionsPerHost` now apply to both the public and the private HTTP server
- A process running longer than 10 minutes is killed and answered with a timeout error
- At most 32 processes run at the same time; further process requests are refused
- At most 32 AI queries can be in flight at the same time; further queries are refused
- Service statistics keep only the 10,000 most recent samples per value, so memory use no longer grows with the number of handled requests
- The limits on processes, AI queries, request threads and file read threads are built-in defaults; they are not configurable yet

#### Statistics

- The `statistics` action no longer blocks the server while a large file is being written; it returns the last snapshot marked `"stale": true` instead
- The AI query service reports the number of `queued` queries and running `agents`; the `fileUploadFailed` counter was removed (failed uploads are reported as failed queries)

### Bug Fixes

#### Crashes

- Fixed a possible crash when a file owner was changed while users or groups were being modified (user data was read from the file service thread)
- Fixed a possible crash when statistics were requested while an email was being sent
- Fixed a possible crash on shutdown: the server now waits for its request threads before releasing the HTTP servers, and AI query threads no longer access the AI query service after it has been destroyed

#### Hangs and leaks

- A hung process no longer keeps its request and response records in memory forever
- A process reporting a read or write error is no longer answered with partial output and destroyed while still running
- An AI query with an empty prompt is refused instead of keeping its worker thread busy forever

#### Data safety

- `users.json` and the file store index are written atomically, so a crash during a write can no longer truncate them and lose users, tokens or access to stored files
- A crashed process is reported as failed even when its exit code is 0
- The `maxBodySize` default was read from an uninitialized value when it was not set in the configuration file

#### Security

- Authentication tokens are no longer written to the log when authentication fails

### Upgrade Notes

- The server needs write permission to its `config/` directory, not only to the files in it: the atomic writes create a temporary file next to `users.json` and the file store index and then rename it
- A file listing, information or download request may see a change to the same file that was requested right after it; for example, a download immediately followed by a removal of the same file may fail. A request sent after a change has completed always sees that change
- The certificates and keys of the server's outgoing HTTP connections are loaded once; replaced certificate files take effect after a restart

### Submodules

- range-ai-lib @ v1.2.0
- range-base-lib @ v1.2.1
- range-build-tools @ v1.1.0
- range-cloud-lib @ v1.3.0

---

## Version 1.1.0

### Improvements

- New AI query service: the `ai-query` action (cloud-tool: `--ai-query`) forwards a structured question — `question` plus optional `fileId`, `fileDescription`, `context` and `language` — to an external AI service
- AI queries are processed asynchronously: submission returns a query id immediately and the answer is fetched with the new `ai-query-result` action (cloud-tool polls transparently); each result is delivered once, only to the submitting user or root, and unfetched results are discarded after one hour
- A query can reference a stored file, read under the caller's access rights: for Claude (Anthropic) it is attached via the Anthropic Files API (PDF, PNG, JPEG, GIF, WebP and UTF-8 text) with content-hash re-use, replace-on-change and least-recently-used eviction against the remote store capacity; otherwise its text is inlined, and oversized or non-text files are rejected
- Per-application AI contexts and guardrails are configurable in `etc/aiqueries.json` (created with defaults on first start)
- New configuration settings: `aiType`, `aiApiUrl`, `aiApiKey`, `aiModel`, `aiMaxTokens`, `aiMaxFileContextSize` and `aiRemoteFileStoreSize` (Anthropic file store capacity, default 100 GB)
- File store writes are atomic: an interrupted write can no longer corrupt a stored file
- Emails are now properly formatted (From/To/Subject headers)
- Access rights changes are saved immediately
- Server log file renamed from `Cloud.log` to `cloud.log` to match the binary name

### Bug Fixes

- Fixed crash on application shutdown
- `cloud_tool.sh` no longer word-splits quoted arguments (e.g. `--json-content` with spaces) when forwarding them to `cloud-tool`
- Fixed possible deadlock on machines with few CPU cores
- Unknown actions now receive an error response instead of leaving the request unanswered
- Authentication token removal now verifies that the token belongs to the requesting user
- Renaming a user to an already existing user name is rejected
- File replace no longer aborts on first removal failure and reports the complete outcome

### Submodules

- range-ai-lib @ v1.1.0
- range-base-lib @ v1.1.0
- range-build-tools @ v1.0.0
- range-cloud-lib @ v1.1.0

---

## Version 1.0.5

### Improvements

- Added max body size configuration to http server

### Bug Fixes

- Guard process signal handlers against double-emit/use-after-move crash

### Submodules

- range-ai-lib @ v1.0.0
- range-base-lib @ v1.0.1
- range-build-tools @ v1.0.0
- range-cloud-lib @ v1.0.2

---

## Version 1.0.4

### Bug Fixes

- Fix SSL error on macOS by seeding system CA certificates

### Submodules

- range-ai-lib @ v1.0.0
- range-base-lib @ v1.0.0
- range-build-tools @ v1.0.0
- range-cloud-lib @ v1.0.0

---

## Version 1.0.3

- Fixed various memory leaks

---

## Version 1.0.2

- Improved HTTP server thread safety, timeout handling, and resource cleanup
- Added certificate expiry validation to RHttpServer and RHttpClient
- Added script to renew expired certificate for local accounts
- Log Qt debug messages

---

## Version 1.0.1

- Print Qt library and core application info on startup

---

## Version 1.0.0

Initial release.
