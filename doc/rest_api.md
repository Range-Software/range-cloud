# Range Cloud - REST API

* [Authentication](#authentication)
  * [Public port](#public-port)
  * [Private port](#private-port)
  * [Permissions](#permissions)
* [Service](#service)
  * [Send a test request (ping) to the cloud server](#send-a-test-request-ping-to-the-cloud-server)
  * [Cloud server statistics](#cloud-server-statistics)
  * [Stop the cloud server](#stop-the-cloud-server)
* [IP filter](#ip-filter)
  * [Get IP filter rules](#get-ip-filter-rules)
  * [Update IP filter rules](#update-ip-filter-rules)
* [File store](#file-store)
  * [List files on the cloud server](#list-files-on-the-cloud-server)
  * [Get file information](#get-file-information)
  * [Upload file to the cloud server](#upload-file-to-the-cloud-server)
  * [Replace file on the cloud server](#replace-file-on-the-cloud-server)
  * [Update file on the cloud server](#update-file-on-the-cloud-server)
  * [Update file access owner on the cloud server](#update-file-access-owner-on-the-cloud-server)
  * [Update file access mode on the cloud server](#update-file-access-mode-on-the-cloud-server)
  * [Update file version on the cloud server](#update-file-version-on-the-cloud-server)
  * [Update file tags on the cloud server](#update-file-tags-on-the-cloud-server)
  * [Download file from the cloud server](#download-file-from-the-cloud-server)
  * [Remove file from the cloud server](#remove-file-from-the-cloud-server)
  * [File audit](#file-audit)
* [Process](#process)
  * [Start a cloud server process](#start-a-cloud-server-process)
* [Process management](#process-management)
  * [List processes on the cloud server](#list-processes-on-the-cloud-server)
  * [Update process access owner on the cloud server](#update-process-access-owner-on-the-cloud-server)
  * [Update process access mode on the cloud server](#update-process-access-mode-on-the-cloud-server)
* [Action management](#action-management)
  * [List actions on the cloud server](#list-actions-on-the-cloud-server)
  * [Update action access owner on the cloud server](#update-action-access-owner-on-the-cloud-server)
  * [Update action access mode on the cloud server](#update-action-access-mode-on-the-cloud-server)
* [User management](#user-management)
  * [List users on the cloud server](#list-users-on-the-cloud-server)
  * [Get user information](#get-user-information)
  * [Add new user](#add-new-user)
  * [Update existing user](#update-existing-user)
  * [Remove existing user](#remove-existing-user)
  * [Register new user with suggested user name](#register-new-user-with-suggested-user-name)
* [User authentication tokens management](#user-authentication-tokens-management)
  * [List authentication tokens for given user](#list-authentication-tokens-for-given-user)
  * [Generate user authentication token](#generate-user-authentication-token)
  * [Remove user authentication token](#remove-user-authentication-token)
* [Group management](#group-management)
  * [List groups on the cloud server](#list-groups-on-the-cloud-server)
  * [Get group information](#get-group-information)
  * [Add new group](#add-new-group)
  * [Remove existing group](#remove-existing-group)
* [Reporting](#reporting)
  * [Submit report](#submit-report)
  * [List reports](#list-reports)
  * [Download reports](#download-reports)
  * [Remove reports](#remove-reports)
* [Artificial intelligence](#artificial-intelligence)
  * [Submit AI query](#submit-ai-query)
  * [Fetch AI query result](#fetch-ai-query-result)

---

## Authentication

The cloud server listens on two HTTPS ports. Both use the same server certificate and the same IP filter rules; they differ in how the user who executes a request is identified.

### Public port

The public port does not ask for a client certificate. A user authenticates by adding two query parameters to any request URL:

* `auth-user` – the user name
* `auth-token` – the content of one of that user's valid authentication tokens (see [User authentication tokens management](#user-authentication-tokens-management))

_NOTE: An authentication token can be used **once**. The server removes it as soon as it has been used to authenticate a request, whether or not the request then succeeds, so a client needs a new token for each request._

```
GET https://<host>:<public-port>/list-files/?auth-user=<user-name>&auth-token=<token>
```

These parameters go alongside any other query parameters, for example `?resource-id=<uid>&auth-user=<user-name>&auth-token=<token>`.

_NOTE: If the parameters are missing, the token does not belong to the user, or the token has expired, the request is **not** rejected; it is executed as the `guest` user. A request then fails only if `guest` is not allowed to run the action. URL-encode the token, and do not log or share request URLs, because they carry the token._

### Private port

The private port requires a TLS client certificate signed by the CA the cloud server trusts. The certificate's common name (CN) is used as the user name; no `auth-user` or `auth-token` parameters are needed. The request is rejected with an "Invalid user" error if no user with that name exists.

```
curl --cert <client-cert.pem> --key <client-key.pem> --cacert <ca.pem> https://<host>:<private-port>/list-files/
```

Authentication tokens are generated on the private port (for example by `root` with `cloud-tool`) and handed to users who connect through the public port.

### Permissions

Each action has an owner and an access mode (see [Action management](#action-management)). The authenticated user, or `guest`, must have execute permission on the action, otherwise the request fails with "Unauthorized access".

---

## Service

### Send a test request (ping) to the cloud server
```
POST https://<host>:<port>/test-request/
```
**Body:**
```
<Any text which will be part of the server response.>
```
**Response:**
```
<Any text which will be part of the server response.>
```

### Cloud server statistics
```
GET https://<host>:<port>/statistics/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "dateTime": {
        "current": "<curent-date-time>",
        "start": "<service-start-date-time>",
        "upTime": "<up-time>"
    },
    "general": {
        "version": "<service-software-version>"
    },
    "services": [
        {
            "index": {
                "bytes": 0,
                "files": {
                    "average": 0,
                    "maximum": 0,
                    "median": 0,
                    "minimum": 0,
                    "p05": 0,
                    "p95": 0,
                    "size": 0
                },
                "size": 0
            },
            "access": {
                "mostDownloadedFiles": [
                    {
                        "id": "<uid>",
                        "fileName": "<file-path>",
                        "fileOwner": "<user-name>",
                        "downloads": 3,
                        "downloaders": ["<user-name>", ...],
                        "updates": 1,
                        "metadataUpdates": 1,
                        "denied": 1,
                        "uploadedBy": "<user-name>",
                        "uploadedAt": "<date-time>",
                        "lastDownloadedBy": "<user-name>",
                        "lastDownloadedAt": "<date-time>",
                        "lastUpdatedBy": "<user-name>",
                        "lastUpdatedAt": "<date-time>"
                    },
                    ...
                ],
                "users": {
                    "<user-name>": {
                        "uploads": 1,
                        "downloads": 2,
                        "updates": 1,
                        "metadataUpdates": 0,
                        "removes": 0,
                        "denied": 1,
                        "failed": 0,
                        "bytesIn": 26,
                        "bytesOut": 18,
                        "lastActivity": "<date-time>"
                    },
                    ...
                }
            },
            "name": "FileService"
        },
        {
            "name": "ActionService",
            "size": 35
        },
        {
            "name": "ProcessService",
            "size": 3
        },
        {
            "name": "ReportService",
            "reports": 0
        },
        {
            "name": "UserService",
            "users": 6
        },
        {
            "name": "MailerService"
        }
    ]
}

```

`access` holds counters per user and the 10 most downloaded files. Counters are rebuilt from the [file audit](#file-audit) log when the server starts, so they cover the audit retention period (90 days by default). Only files still in the store are listed. `uploads` includes `file-replace`, `updates` counts content updates (`file-update`) and `metadataUpdates` counts owner, mode, version and tag changes. Refused requests count as `denied` and other errors as `failed`, not as successful operations.

### Stop the cloud server
```
GET https://<host>:<port>/stop/
```
**Body:**
```
<empty>
```
**Response:**
```
<status-message>
```

---

## IP filter

The IP filter applies to both the public and the private port. A whitelisted address is always allowed and a blacklisted address is always blocked. Any other address is allowed in mode `"blacklist"` and blocked in mode `"whitelist"`. Entries are IPv4 or IPv6 addresses or subnets in CIDR notation. Both actions are allowed only to root by default.

### Get IP filter rules
```
GET https://<host>:<port>/ip-filter-info/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "mode": "<blacklist|whitelist>",
    "whitelist": [
        "<address-or-subnet-1>",
        ...
    ],
    "blacklist": [
        "<address-or-subnet-1>",
        ...
    ]
}
```

### Update IP filter rules
```
POST https://<host>:<port>/ip-filter-update/
```
**Body:**
```
{
    "mode": "<blacklist|whitelist>",
    "whitelist": [
        "127.0.0.1",
        "::1",
        "10.0.0.0/8"
    ],
    "blacklist": [
        "203.0.113.0/24"
    ]
}
```
_NOTE: Each key is optional, but at least one must be present. A key which is present replaces the current value; an empty array clears the list. The update is refused if any entry is invalid or if the new rules would block the address the request came from. On success the rules are applied immediately on both ports and stored in the configuration file._
**Response:**
```
<new rules in the same form as for ip-filter-info>
```

---

## File store

_NOTE: In every file information object, `created` and `updated` are date-time strings in Qt text format, local time of the server (for example `Thu Nov 12 01:10:51 2026`), not numbers of seconds. `md5Checksum` is the MD5 checksum of the file content, Base64-encoded without trailing `=` padding (for example `1B2M2Y8AsgTpgAmY7PhCfg`); it is empty if the checksum could not be computed._

### List files on the cloud server
```
GET https://<host>:<port>/list-files/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "files": [
        {
            "id": "<uid>",
            "path": "<file-path>",
            "size": "<bytes>",
            "created": "<date-time>",
            "updated": "<date-time>",
            "version": "<version>",
            "access": {
                "mode": {
                    "user": <access-mode>,
                    "group": <access-mode>,
                    "other": <access-mode>
                },
                "owner": {
                    "user": "<owner-username>",
                    "group": "<owner-group>"
                }
            },
            "tags": [
                "<tag-1>",
                "<tag-2>",
                ...
                "<tag-n>"
            ],
            "md5Checksum": "<md5-base64>"
        }
    ]
}
```

### Get file information
```
GET https://<host>:<port>/file-info/?resource-id=<uid>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Upload file to the cloud server
```
PUT https://<host>:<port>/file-upload/?resource-name=<file-path>
```
**Body:**
```
<content of the file to be uploaded>
```
**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Replace file on the cloud server
All files with given file name and owned by the requester will be replaced (removed) by provided file.
_NOTE: All additional information such as tags, version and custom access rights will be reset to initial values._
```
PUT https://<host>:<port>/file-replace/?resource-name=<file-path>
```
**Body:**
```
<content of the file to be uploaded>
```
**Response:**
```
{
    "upload": {
        "id": "<uid>",
        "path": "<file-path>",
        "size": "<bytes>",
        "created": "<date-time>",
        "updated": "<date-time>",
        "version": "<version>",
        "access": {
            "mode": {
                "user": <access-mode>,
                "group": <access-mode>,
                "other": <access-mode>
            },
            "owner": {
                "user": "<owner-username>",
                "group": "<owner-group>"
            }
        },
        "tags": [
            "<tag-1>",
            "<tag-2>",
            ...
            "<tag-n>"
        ],
        "md5Checksum": "<md5-base64>"
    },
    "remove": [
        ...
    ]
}
```

### Update file on the cloud server
```
PUT https://<host>:<port>/file-update/?resource-id=<uid>&resource-name=<file-path>
```
**Body:**
```
<content of the file to be updated>
```
**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Update file access owner on the cloud server
```
POST https://<host>:<port>/file-update-access-owner/?resource-id=<uid>
```
**Body:**
```
{
    "user": "<owner-username>",
    "group": "<owner-group>"
}
```
**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Update file access mode on the cloud server
```
POST https://<host>:<port>/file-update-access-mode/?resource-id=<uid>
```
**Body:**
```
{
    "user": <access-mode>,
    "group": <access-mode>,
    "other": <access-mode>
}
```
**`<access-mode>`:**

* 0 = No access
* 1 = `--x`
* 2 = `-w-`
* 3 = `-wx`
* 4 = `r--`
* 5 = `r-x`
* 6 = `rw-`
* 7 = `rwx`

**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Update file version on the cloud server
```
POST https://<host>:<port>/file-update-version/?resource-id=<uid>
```
**Body:**
```
1.2.3
```
**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Update file tags on the cloud server

```
POST https://<host>:<port>/file-update-tags/?resource-id=<uid>
```
**Body:**
```
<tag-1>,<tag-2>,...,<tag-n>
```
**Response:**
```
{
    "id": "<uid>",
    "path": "<file-path>",
    "size": "<bytes>",
    "created": "<date-time>",
    "updated": "<date-time>",
    "version": "<version>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    },
    "tags": [
        "<tag-1>",
        "<tag-2>",
        ...
        "<tag-n>"
    ],
    "md5Checksum": "<md5-base64>"
}
```

### Download file from the cloud server
```
GET https://<host>:<port>/file-download/?resource-id=<uid>
```
**Body:**
```
<empty>
```
**Response:**
```
<content of the file to be uploaded>
```

### Remove file from the cloud server
```
GET https://<host>:<port>/file-remove/?resource-id=<uid>
```
**Body:**
```
<empty>
```
**Response:**
```
<uid>
```

### File audit
Show who uploaded, downloaded, updated or removed files, newest first.
```
POST https://<host>:<port>/file-audit/?resource-id=<uid>&resource-name=<user-name>
```
Both query parameters are optional: `resource-id` returns only events of that file and `resource-name` returns only events executed by that user.

**Body (optional):**
```
{
    "from": "<date-time>",
    "to": "<date-time>",
    "action": "<action-name>",
    "limit": 100
}
```
* `from`, `to` – ISO 8601 date-time limits, for example `2026-12-01T00:00:00Z`
* `action` – only events of this action, for example `file-download`
* `limit` – maximum number of events (default 100, maximum 10000)

**Response:**
```
{
    "events": [
        {
            "time": "<date-time>",
            "action": "file-download",
            "user": "<user-name>",
            "from": "<ip-address>",
            "fileId": "<uid>",
            "fileName": "<file-path>",
            "fileOwner": "<user-name>",
            "fileVersion": "<version>",
            "size": 17,
            "result": "success",
            "errorType": 0
        },
        {
            "time": "<date-time>",
            "action": "file-replace",
            ...
            "replacedFileIds": ["<uid>", ...],
            "result": "success",
            "errorType": 0
        },
        {
            "time": "<date-time>",
            "action": "file-update",
            ...
            "result": "denied",
            "errorType": 15,
            "error": "Unauthorized."
        },
        ...
    ],
    "truncated": false,
    "summary": {
        <per-file counters, see "mostDownloadedFiles" in statistics>
    }
}
```
* `result` – `success`, `denied` (not authorized) or `failed` (any other error)
* `size` – bytes received for `file-upload`, `file-replace` and `file-update`; file size for other actions
* `from` – requestor IP address; missing if address recording is disabled
* `truncated` – `true` if more events matched than `limit`
* `summary` – only when `resource-id` is given and the file is still in the store

Every file store action is recorded: uploads, replaces, updates, access owner, access mode, version and tag changes, downloads and removals. This includes refused and failed attempts. `list-files` and `file-info` are recorded only if `fileAuditIncludeReads` is enabled. Downloads made by the AI query service on behalf of a user are recorded under that user, with no address.

What a user sees:
* `root` (or any member of the `root` group) – all events
* any other user – their own events, plus every event of the files they own (also events recorded before they became the owner). For events of other users, `from` is removed

By default the action can be executed by the `users` group.

_NOTE: The audit log is stored in `log/file-audit/file-audit-<YYYY-MM-DD>.log` (one Json object per line, one file per UTC day) in the cloud directory. Files older than `fileAuditRetentionDays` are removed. See [configuration](deploy_native.md#file-audit) to change the directory or retention, or to disable auditing._

---

## Process


### Start a cloud server process

```
POST https://<host>:<port>/process/
```
**Body:**
Following is an example of "hello-world" process.
```
{
    "name": "hello-world",
    "arguments": {
        "value1": "v1",
        "value2": "v2"
    }
}
```
**Response:**
```
<process output>
```

---

## Process management

### List processes on the cloud server
```
GET https://<host>:<port>/list-processes/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "processes": [
        {
            "name": "<process-name>",
            "executable": "<path-to-executable>",
            "arguments": "<process-command-line-arguments>",
            "access": {
                "mode": {
                    "user": <access-mode>,
                    "group": <access-mode>,
                    "other": <access-mode>
                },
                "owner": {
                    "user": "<owner-username>",
                    "group": "<owner-group>"
                }
            }
        }
    ]
}
```

### Update process access owner on the cloud server
```
POST https://<host>:<port>/process-update-access-owner/?resource-name=<resource-name>
```
**Body:**
```
{
    "user": "<owner-username>",
    "group": "<owner-group>"
}
```
**Response:**
```
{
    "name": "<process-name>",
    "executable": "<path-to-executable>",
    "arguments": "<process-command-line-arguments>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    }
}
```

### Update process access mode on the cloud server
```
POST https://<host>:<port>/process-update-access-mode/?resource-name=<resource-name>
```
**Body:**
```
{
    "user": <access-mode>,
    "group": <access-mode>,
    "other": <access-mode>
}
```
**`<access-mode>`:**

* 0 = No access
* 1 = `--x`
* 2 = `-w-`
* 3 = `-wx`
* 4 = `r--`
* 5 = `r-x`
* 6 = `rw-`
* 7 = `rwx`

**Response:**
```
{
    "name": "<process-name>",
    "executable": "<path-to-executable>",
    "arguments": "<process-command-line-arguments>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    }
}
```

---

## Action management

### List actions on the cloud server
```
GET https://<host>:<port>/list-actions/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "actions": [
        {
            "name": "<action-name>",
            "access": {
                "mode": {
                    "user": <access-mode>,
                    "group": <access-mode>,
                    "other": <access-mode>
                },
                "owner": {
                    "user": "<owner-username>",
                    "group": "<owner-group>"
                }
            }
        }
    ]
}
```

### Update action access owner on the cloud server
```
POST https://<host>:<port>/action-update-access-owner/?resource-name=<resource-name>
```
**Body:**
```
{
    "user": "<owner-username>",
    "group": "<owner-group>"
}
```
**Response:**
```
{
    "name": "<action-name>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    }
}
```

### Update action access mode on the cloud server
```
POST https://<host>:<port>/action-update-access-mode/?resource-name=<resource-name>
```
**Body:**
```
{
    "user": <access-mode>,
    "group": <access-mode>,
    "other": <access-mode>
}
```
**`<access-mode>`:**

* 0 = No access
* 1 = `--x`
* 2 = `-w-`
* 3 = `-wx`
* 4 = `r--`
* 5 = `r-x`
* 6 = `rw-`
* 7 = `rwx`

**Response:**
```
{
    "name": "<action-name>",
    "access": {
        "mode": {
            "user": <access-mode>,
            "group": <access-mode>,
            "other": <access-mode>
        },
        "owner": {
            "user": "<owner-username>",
            "group": "<owner-group>"
        }
    }
}
```

---

## User management

### List users on the cloud server
```
GET https://<host>:<port>/list-users/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "users": [
        {
            "name": "<user-name>",
            "groups": [
                "<group-name-1>",
                "<group-name-2>",
                ...
                "<group-name-n>"
            ],
            "quotas": {
                "files": {
                    "fileCount": "100",
                    "fileSize": "104857600",
                    "storeSize": "104857600"
                }
            }
        }
    ]
}
```

### Get user information
```
GET https://<host>:<port>/user-info/?resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "name": "<user-name>",
    "groups": [
        "<group-name-1>",
        "<group-name-2>",
        ...
        "<group-name-n>"
    ],
    "quotas": {
        "files": {
            "fileCount": "100",
            "fileSize": "104857600",
            "storeSize": "104857600"
        }
    }
}
```
If no `<user-name>` is provided caller user information will be returned.

### Add new user
```
GET https://<host>:<port>/user-add/?resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "name": "<user-name>",
    "groups": [
        "<group-name-1>",
        "<group-name-2>",
        ...
        "<group-name-n>"
    ],
    "quotas": {
        "files": {
            "fileCount": "100",
            "fileSize": "104857600",
            "storeSize": "104857600"
        }
    }
}
```

### Update existing user
```
POST https://<host>:<port>/user-update/?resource-name=<user-name>
```
**Body:**
```
{
    "name": "<user-name>",
    "groups": [
        "<group-name-1>",
        "<group-name-2>",
        ...
        "<group-name-n>"
    ],
    "quotas": {
        "files": {
            "fileCount": "100",
            "fileSize": "104857600",
            "storeSize": "104857600"
        }
    }
}

```
_NOTE: If **"quotas:"** object is not provided or empty, default values will be set._
**Response:**
```
{
    "name": "<user-name>",
    "groups": [
        "<group-name-1>",
        "<group-name-2>",
        ...
        "<group-name-n>"
    ],
    "quotas": {
        "files": {
            "fileCount": "100",
            "fileSize": "104857600",
            "storeSize": "104857600"
        }
    }
}
```

### Remove existing user
```
GET https://<host>:<port>/user-remove/?resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
<user-name>
```

### Register new user with suggested user name
```
GET https://<host>:<port>/user-register/?resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "user": {
        "name": "<user-name>",
        "groups": [
            "<group-name-1>",
            "<group-name-2>"
        ]
    },
    "quotas": {
        "files": {
            "fileCount": "100",
            "fileSize": "104857600",
            "storeSize": "104857600"
        }
    },
    "tokens": [
        {
            "content": "<token>",
            "id": "<uid>",
            "resource": "<user-name>",
            "validity": "<timestamp>"
        }
    ]
}
```

---

## User authentication tokens management

_NOTE: `resource-name` is the user whose tokens are listed, generated or removed. The request is refused with "Unauthorized" unless the executing user is that user, `root`, or a member of the `root` group. `validity` is the expiry time in seconds since 1970-01-01 UTC._

### List authentication tokens for given user
```
GET https://<host>:<port>/list-user-tokens/?resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "tokens": [
        {
            "content": "<token>",
            "id": "<uid>",
            "resource": "<user-name>",
            "validity": "<timestamp>"
        }
    ]
}
```

### Generate user authentication token
```
GET https://<host>:<port>/user-token-generate/?resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "content": "<token>",
    "id": "<uid>",
    "resource": "<user-name>",
    "validity": "<timestamp>"
}
```
_NOTE: A new token is valid for one month or until it is used once to authenticate a request, whichever comes first. The user is also notified by email that a token was created._

### Remove user authentication token
```
GET https://<host>:<port>/user-token-remove/?resource-id=<uid>&resource-name=<user-name>
```
**Body:**
```
<empty>
```
**Response:**
```
<uid>
```
_NOTE: `resource-name` is optional. If it is left out, the token is removed from the user who owns it; the executing user must still be that user, `root`, or a member of the `root` group._

---

## Group management

### List groups on the cloud server
```
GET https://<host>:<port>/list-groups/
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "groups": [
        {
            "name": "<group-name>"
        }
    ]
}
```

### Get group information
```
GET https://<host>:<port>/group-info/?resource-name=<group-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "name": "<group-name>"
}
```

### Add new group
```
GET https://<host>:<port>/group-add/?resource-name=<group-name>
```
**Body:**
```
<empty>
```
**Response:**
```
{
    "name": "<group-name>"
}
```

### Remove existing group
```
GET https://<host>:<port>/group-remove/?resource-name=<group-name>
```
**Body:**
```
<empty>
```
**Response:**
```
<group-name>
```

---

## Reporting

### Submit report
```
POST https://<host>:<port>/report-submit/
```
**Body:**
```
{
    "created": "<date-time>",
    "report": "<report-text-base64>",
    "comment": "<comment-text-base64>"
}
```
_NOTE: `created` uses the same date-time format as file information (for example `Thu Nov 12 01:10:51 2026`). `report` and `comment` are UTF-8 text encoded in Base64._

**Response:**
```
Report (id=<uid>) has been stored.
```

By default the action can be executed by everybody, including guests.

_NOTE: The former name `submit-report` is still accepted in the URL, for older clients._

### List reports
List stored reports without their content, newest first.
```
POST https://<host>:<port>/list-reports/
```
**Body (optional):**
```
{
    "from": "<date-time>",
    "to": "<date-time>",
    "user": "<user-name>",
    "ids": ["<uid>", ...],
    "limit": 100
}
```
* `from`, `to` – ISO 8601 limits of the time when the server received the report, for example `2026-12-01T00:00:00Z`
* `user` – only reports submitted by this user (`guest` for reports submitted without authentication)
* `ids` – only reports with these IDs
* `limit` – maximum number of reports (default 100, or 1000 when `ids` is given; maximum 1000)

An unknown key is refused.

**Response:**
```
{
    "reports": [
        {
            "id": "<uid>",
            "user": "<user-name>",
            "address": "<ip-address>:<port>",
            "received": "<date-time>",
            "created": "<date-time>",
            "size": 48,
            "commentPreview": "<beginning-of-the-comment>"
        },
        ...
    ],
    "truncated": false
}
```
* `received` – time when the server received the report (ISO 8601, UTC)
* `created` – time sent by the client, in the client's local time and the same format as in `report-submit`
* `size` – size of the report text in bytes
* `commentPreview` – first 120 characters of the comment, as plain text
* `truncated` – `true` if more reports matched the filter than were returned
* `missing` – requested `ids` which do not exist; present only if there are any
* `unreadable` – IDs of reports whose file could not be read; present only if there are any

By default `list-reports`, `report-download` and `report-remove` can be executed only by the `root` group, because reports may contain personal data.

### Download reports
Download a single report:
```
POST https://<host>:<port>/report-download/?resource-id=<uid>
```
or all reports matching a filter:
```
POST https://<host>:<port>/report-download/
```
**Body:** the same filter as in [List reports](#list-reports), required if `resource-id` is not given.

**Response:**
```
{
    "reports": [
        {
            "id": "<uid>",
            "user": "<user-name>",
            "address": "<ip-address>:<port>",
            "received": "<date-time>",
            "record": {
                "created": "<date-time>",
                "report": "<report-text-base64>",
                "comment": "<comment-text-base64>"
            }
        },
        ...
    ],
    "truncated": false
}
```
`record` has the same form as the body of `report-submit`. The response has the same form for one or more reports. At most about 64 MiB of reports is returned at once; if `truncated` is `true`, set `to` to the `received` time of the last report to get older ones.

### Remove reports
Permanently remove a single report:
```
POST https://<host>:<port>/report-remove/?resource-id=<uid>
```
or all reports matching a filter:
```
POST https://<host>:<port>/report-remove/
```
**Body:** the same filter as in [List reports](#list-reports), required if `resource-id` is not given. It must contain at least one of `from`, `to`, `user` or `ids`; `limit` alone is refused, and so are `resource-id` and a filter together.

**Response:**
```
{
    "removed": ["<uid>", ...],
    "truncated": false
}
```
* `removed` – IDs of the removed reports
* `truncated` – `true` if more reports matched the filter than `limit` allowed to remove; repeat the request to remove them
* `missing` – requested `ids` which do not exist; present only if there are any
* `unreadable` – IDs of reports which were kept because their file could not be read to check `user`; present only if there are any
* `failed` – IDs of reports which matched, but could not be removed; present only if there are any

Newest reports are removed first. An unknown `resource-id` is answered with `404 Not Found`. If no matching report could be removed, the request fails.

Reports with a damaged file can be removed by ID or time.

---

## Artificial intelligence

### Submit AI query

Forwards the query, via `range-ai-lib`, to the AI service configured on the cloud server
(`aiType`, `aiApiUrl`, `aiApiKey`, `aiModel`, `aiMaxTokens` in the server configuration).
The query is processed asynchronously: the request is acknowledged immediately with a
query `id` and `status` `pending`, and the generated answer is retrieved afterwards with
[Fetch AI query result](#fetch-ai-query-result).

```
POST https://<host>:<port>/ai-query/
```
**Body:**
The `application` field selects a server-side context and guardrails for the query.
Recognized values are defined in the server's `etc/aiqueries.json` file (each entry has a
`name`, optional `aliases`, and a `systemPrompt`; the file is created with default entries
`family-tree` and `finite-element-analysis` on first start). Any other value (or an empty
field) uses the `defaultSystemPrompt` from the same file. The `model` field is optional;
when empty the server default model is used.

The `query` object carries the question itself plus optional supporting fields:
`fileId` (UUID of a resource file stored in Range Cloud), `fileDescription`
(free-form client-supplied description of the referenced file, e.g. what it is and
why it is attached), `context` (free-form text supplied by the client to ground the
answer) and `language` (preferred response language). Only `question` is mandatory.

When `fileId` is set, the server reads the file through the file service under the
authenticated executor's access rights (read permission is required; an unauthorized
or unknown id yields an error response) and embeds an in-memory snapshot of its
content into the query context. The snapshot is taken at submission time — later
changes to the stored file do not affect a running query. The file is embedded into
the agent prompt inside a fenced block together with its metadata (name, the
optional `fileDescription`, version, tags, size, update time) and a configurable
preamble (`filePromptPreamble` in `etc/aiqueries.json`) instructing the model to
treat the content as data. Files larger than the server's `aiMaxFileContextSize`
configuration value (default 262144 bytes) and files that are not valid UTF-8 text
are rejected. An empty or absent `fileId` is valid and means no file is accessed.
```
{
    "application": "family-tree",
    "model": "claude-sonnet-4-6",
    "query": {
        "question": "Summarize the contents of my latest report.",
        "fileId": "123e4567-e89b-12d3-a456-426614174000",
        "fileDescription": "My latest report.",
        "context": "",
        "language": "en"
    }
}
```
**Response:**
```
{
    "id": "d7a749a0-0d3b-4e4c-8d29-c1abb036150f",
    "status": "pending",
    "request": {
        "application": "family-tree",
        "model": "claude-sonnet-4-6",
        "query": {
            "question": "Summarize the contents of my latest report.",
            "fileId": "123e4567-e89b-12d3-a456-426614174000",
            "fileDescription": "My latest report.",
            "context": "",
            "language": "en"
        }
    },
    "response": ""
}
```

### Fetch AI query result

Fetches the result of a previously submitted AI query by the `id` returned from
[Submit AI query](#submit-ai-query). While the query is still being processed the
response carries `status` `pending` and an empty `response`; clients should poll
until `status` becomes `completed`. A completed result is returned exactly once and
is then discarded on the server; unfetched results are discarded after one hour.
Only the user who submitted the query (or `root`) may fetch its result. An unknown,
already fetched, or expired id yields an error response.

```
GET https://<host>:<port>/ai-query-result/?resource-id=<query-id>
```
**Response:**
```
{
    "id": "d7a749a0-0d3b-4e4c-8d29-c1abb036150f",
    "status": "completed",
    "request": {
        "application": "family-tree",
        "model": "claude-sonnet-4-6",
        "query": {
            "question": "Summarize the contents of my latest report.",
            "fileId": "123e4567-e89b-12d3-a456-426614174000",
            "fileDescription": "My latest report.",
            "context": "",
            "language": "en"
        }
    },
    "response": "<AI generated answer>"
}
```
