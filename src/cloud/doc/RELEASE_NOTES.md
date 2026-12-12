## Version 1.3.0

### Improvements

- File audit: every upload, replace, update, metadata change, download and removal is written to a daily audit log in `log/file-audit/`, including refused and failed attempts. The log records the user, time, client IP address, file id, name, owner, version and size. The new `file-audit` action (`cloud-tool --file-audit`) queries it by file, user, action and time range. `root` sees all events; other users see their own events and all events of files they own. Settings: `fileAuditEnabled`, `fileAuditDirectory`, `fileAuditRetentionDays` (default 90), `fileAuditRecordRemoteAddress` and `fileAuditIncludeReads`
- `statistics` reports per-user counters (uploads, downloads, updates, removals, denied and failed requests, bytes in and out, last activity) and the 10 most downloaded files with their downloaders. The counters are rebuilt from the audit log at start-up
- Revoked client certificates are refused. The private port reads the Range CA database (`<rangeCaDirectory>/intermediateCA/index.txt`) and answers requests made with a revoked certificate with `403 Forbidden`. The database is re-read when it changes, so `range_ca.sh revoke` takes effect immediately, without a restart or a new CRL. Previously revocation had no effect until the certificate expired
- `cloud_setup.sh` issues the server certificate with subject alternative names: the common name and `127.0.0.1`, so local clients connecting to `127.0.0.1` (the `cloud-tool` default) pass host name verification
- Reports can be listed and downloaded with the new actions `list-reports` and `report-download` (`cloud-tool --list-reports`, `--report-download`): a single report by ID, or several by time, user or a list of IDs. `cloud-tool` prints them or writes one file per report into `--resource-path`. Only the `root` group is allowed by default
- Reports can be removed with the new action `report-remove` (`cloud-tool --report-remove`), by ID or by the same filter as `list-reports`. A filter which would match all reports is refused. The server log records who removed which report. Only the `root` group is allowed by default
- `cloud-tool --report-submit --resource-path=<file>` submits a text file as a report, with an optional plain text comment in `--json-content='{"comment": "..."}'`. It is not limited by the length of the command line. The previous form with a whole report record in `--json-content` still works
- Reports are stored as Json (`reports/<UTC time>Z-<id>.json`). Existing `.rpt` files stay in place and can be listed and downloaded too
- Range CA 1.1.0: single `range_ca.sh` entry point, certificate listing, intermediate CA renewal, optional encrypted root key, random serial numbers and current certificate profiles. See `range-ca/doc/RELEASE_NOTES.md`

### Bug Fixes

- `cloud_setup.sh` treated any existing `--range-ca` directory as an existing CA (true for the default, the packaged `range-ca` directory) and then failed to sign certificates; for a new path it called `ca_setup.sh` from the directory that did not exist yet. It now checks for an actual CA and runs setup from the packaged scripts
- Several clients requesting certificates at the same time (`process-csr`) could corrupt the CA database or get duplicate serial numbers. Range CA now locks the CA while signing
- Requests for an unknown action, or with a wrong HTTP method, were answered with "Not found" but status `200 OK`. The status is now `404 Not Found`
- Submitting a report answered "has been stored" even if writing the report failed, for example on a full disk. The failure is now returned to the client and no incomplete file is left behind
- `cloud-tool` with invalid Json submitted an empty report; it now fails
- The mailer ignored the result of `sendmail`: a failing `sendmail` was counted as sent, and a missing one was logged as "timed out". It now checks that `sendmail` starts, finishes in time and exits with code 0, and logs its error output. A successful send is logged as "handed over to sendmail": delivery itself happens later in the system mail service (e.g. the `sendmail` or `postfix` daemon), and its failures appear only in the system mail log

#### Security

- `process-csr` read the common name of a CSR with a pattern that stopped at the first unexpected character, so a user could get a certificate whose common name differed from the one that was authorized (e.g. `alice evil` for user `alice`). A CSR must now contain exactly one common name, which is compared whole; Range CA also rejects names with characters other than letters, digits, `@`, `.`, `_` and `-`

### Upgrade Notes

- The `submit-report` action was renamed to `report-submit` (`cloud-tool --report-submit`), in line with `report-download`. Its access rights in `actions.json` are carried over on first start. Requests to the old `/submit-report/` URL are still accepted, so existing clients keep working, but scripts using `cloud-tool --submit-report` must be changed
- The `process-report` process was removed; use the `report-submit` action instead. Existing installations keep it until its entry is removed from `etc/processes.json` (with the server stopped) and `processes/process_report.sh` is deleted. Reports it stored remain in `var/process-report`; they are not listed by `list-reports`
- The `list-reports`, `report-download` and `report-remove` actions are added to `actions.json` on first start, executable only by the `root` group. Reports may contain personal data such as contact e-mail addresses; consider this before allowing other groups
- Scripts reading `reports/*.rpt` directly must be changed: new reports are `.json` files with the report text encoded in Base64
- The `file-audit` action is added to `actions.json` on first start, executable by the `users` group. The audit log contains user names and IP addresses; set `fileAuditRecordRemoteAddress` to `"false"` if IP addresses must not be stored
- Range CA scripts are copied into the CA directory when it is set up, and `cloud_update_software.sh` does not update them. Copy the packaged `range-ca/scripts/*.sh` (including the new `lib.sh`) into `<range-ca>/scripts` and run `range_ca.sh crl` once. The root and intermediate CA do not have to be regenerated and existing certificates stay valid. `range_cloud_deploy.sh --action=update` (range-cloud-setup) does this, after backing up the CA
- After the update, check that the server logs `Loaded certificate database ".../intermediateCA/index.txt"`. If it logs that the database does not exist, revocation is not checked: correct `rangeCaDirectory` in `etc/configuration.json`
- Existing server certificates keep their names; only certificates issued by `cloud_setup.sh` from now on include `127.0.0.1`
- Client certificates signed by Range CA (including `process-csr`) are now valid for 180 days instead of 365
- Emails (e.g. "Authentication token created") need a running mail service on the server. On AlmaLinux/RHEL 9 with the `sendmail` package, run `systemctl enable --now sendmail sm-client`; RHEL 10 no longer ships `sendmail`, so install and enable `postfix` there

### Submodules

- range-cloud-lib @ v1.5.0
- range-ca @ v1.1.0

---

## Version 1.2.1

### Improvements

- `cloud-tool --help` lists after each action the file options it needs, for example `--file-info ... (requires --resource-id)`
- `cloud-tool --ai-query-result --resource-id=<query-id>` fetches the result of an AI query submitted earlier, and waits for it if it is still pending. Previously the option was accepted and ignored
- `user-token-remove` no longer needs `resource-name`; without it the token is removed from the user who owns it

### Bug Fixes

- `cloud-tool --process-update-access-owner` and `--process-update-access-mode` changed the access of the action with the given name instead of the process
- `cloud-tool --user-token-remove` always failed with "Unauthorized", because it sends only the token id and the server required the user name too. This also fixes removing tokens from other clients which send only the token id
- Changing the access rights of a process that does not exist reported "Action name ... does not exist" instead of "Process name ... does not exist"

#### Security

- Authentication tokens are no longer written to the log. The server logged the full URL of every request on the public port, including the `auth-token` query parameter; the token value is now shown as `<hidden>`

### Upgrade Notes

- Logs written by earlier versions may contain valid authentication tokens. Remove or restrict access to old log files, or remove and regenerate the affected tokens

### Submodules

- range-cloud-lib @ v1.4.1

---

## Version 1.2.0

### Requirements

- Qt 6.12 is now the minimum required version (CMake 3.25 minimum)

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

#### Access control

- New configuration settings `ipWhitelist` and `ipBlacklist` (JSON arrays of IP addresses or CIDR subnets, IPv4 or IPv6, for example `"203.0.113.7"` or `"10.0.0.0/8"`) and `ipFilterMode` (`"blacklist"` or `"whitelist"`, default `"blacklist"`)
- A whitelisted address is always allowed and a blacklisted address is always blocked. Other addresses are allowed in mode `"blacklist"` and blocked in mode `"whitelist"`
- The rules apply to both the public and the private HTTP server. A refused connection is closed before the TLS handshake and logged
- An invalid entry or mode stops the server at start-up instead of being ignored
- New actions `ip-filter-info` and `ip-filter-update` (cloud-tool: `--ip-filter-info`, `--ip-filter-update --json-content='{"mode": "...", "whitelist": [...], "blacklist": [...]}'`) show and change the rules while the server is running. Only root may run them by default. An update replaces the keys it contains, takes effect immediately on both ports and is saved to `configuration.json`. It is refused if an entry is invalid or if the new rules would block the address the request came from
- `configuration.json` is written atomically, so a crash during a write can no longer truncate it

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
- The default `ipFilterMode` is `"blacklist"` with empty lists, so existing installations accept connections as before. In mode `"whitelist"`, add the addresses `cloud-tool` and local scripts connect from (for example `127.0.0.1` and `::1`), or they will be refused too. Changes made by editing `configuration.json` take effect after a restart; changes made with `ip-filter-update` take effect immediately. The new actions are added to `actions.json` at start-up with root as the owner

### Submodules

- range-ai-lib @ v1.2.0
- range-base-lib @ v1.2.2
- range-build-tools @ v1.2.0
- range-cloud-lib @ v1.4.0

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
