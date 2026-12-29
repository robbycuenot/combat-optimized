# Problem reports

SETTINGS, REPORT A PROBLEM sends the last five [logs](log.md) to https://combat-optimized-logs.cuenot.io when the player presses A, and shows a short code. Nothing is sent without that. The code can be named where the problem is discussed.

Sent: the logs, the version, the kind of problem, a number drawn for this report and one drawn once for this console (`E:\halo-reports.id`; delete it to get another). Not sent: profiles, saved games, serial numbers. The server does not keep the network address and deletes reports after 180 days.

The page uses the connection and the borrowed memory of the [updater](updates.md), and trusts only Amazon's certificate authorities for this server. The work is in `port/update/report.h`, the page in `port/menu/settings_screens.h`. After a failure, A sends the same report again under the same number, so that the server does not keep it twice.

This is the form both sides keep to. Old versions stay in use, so `/v1` must go on working.

## Request

```
POST /v1/reports HTTP/1.1
Host: combat-optimized-logs.cuenot.io
User-Agent: combat-optimized/0.86.0
Content-Type: application/octet-stream
Content-Length: <n>
Connection: close
```

The body is at most **2 MiB** (2,097,152 bytes), not compressed:

```
COR1\n
<manifest: one line of JSON, UTF-8, at most 16 KiB>\n
<bytes of part 1><bytes of part 2>...
```

Manifest:

```json
{"schema":1,"report":"7f0c...32 lowercase hex digits","install":"32 lowercase hex digits",
 "version":"0.86.0","build":8600,"commit":"0f409d1",
 "problem":"froze","note":"",
 "parts":[{"name":"session-0.log","type":"log","bytes":1523},
          {"name":"session-1.log","type":"log","bytes":4201}]}
```

| Field | Rule |
|---|---|
| `schema` | integer, `1` |
| `report` | 32 lowercase hex digits, random for each report. A retry sends the same value |
| `install` | 32 lowercase hex digits, random, made at the first report. Not derived from the console |
| `version` | `^\d+\.\d+\.\d+$` |
| `build` | integer, 0 to 999999 |
| `commit` | `^[0-9a-f]{0,40}$` |
| `problem` | `froze`, `crashed`, `no_picture`, `slow`, `graphics`, `sound`, `controls`, `update`, `other`. Store an unknown value matching `^[a-z_]{1,24}$` as it is |
| `note` | free text, at most 500 characters, may be empty |
| `parts` | 1 to 16 entries |
| `parts[].name` | `^[a-z0-9][a-z0-9._-]{0,47}$`, unique in the report |
| `parts[].type` | `log` (text) or `bin`. Store an unknown value matching `^[a-z_]{1,16}$` as it is |
| `parts[].bytes` | integer, 0 or more. All of them together must equal what follows the manifest exactly |

Ignore unknown fields, so that the game can add some without a server change. Everything else that breaks a rule is a `400`.

## Answer

`Content-Type: text/plain`, ASCII, at most 1 KiB, one `key=value` per line:

```
status=ok
code=K7QF-3M9P-XT
message=This is fixed in 0.86.1. Choose SETTINGS, UPDATE.
```

`message` is optional, at most 160 printable ASCII characters. The game shows it to the player. It can point players to a fix.

| HTTP | `status` | When | The game says |
|---|---|---|---|
| 201 | `ok` | stored | thanks, and the code |
| 200 | `ok` | this `report` was stored before; same code | the same |
| 400 | `bad` | body breaks the rules | could not be sent |
| 413 | `large` | over 2 MiB | could not be sent |
| 429 | `busy` | over a limit | try again tomorrow |
| 503 | `closed` | switched off, or storage failed | try again later |

API Gateway creates some errors itself (its own 413, 429 and 5xx) with a JSON body. That is fine: the game goes by the HTTP number and only reads the body on 200 and 201.

`GET /v1/health` answers `200` with `status=ok`. It must not touch storage.

## The code

Derived from `report`, so a retry gets the same one without another lookup table: SHA-256 of the 32 ASCII hex digits, the first 50 bits of the digest as 10 characters of Crockford base32 (`0123456789ABCDEFGHJKMNPQRSTVWXYZ`), shown as `XXXX-XXXX-XX`. Store it without dashes. The code is a name, not a password: nothing can be read with it.
