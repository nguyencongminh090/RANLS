# Engine sessions

Existing Rapfi settings and `.ptc` version 1 extensions work with the default
profile. The application uses a private [libgomo runtime](../third_party/libgomo/README.md)
and starts the executable directly through GIO. The engine sees a single
ordered stream of commands. Its stderr appears separately in the debug log.

## Choose an engine

Use Settings to select the executable. The following keys are saved with the
engine settings. Use `!info set <key> <value>` in the console, then
`!engine reload` to apply startup changes.

| Key | Meaning |
| --- | --- |
| `protocol_profile_path` | Leave empty for Rapfi. Use `gomocup` for a basic peer or supply the absolute path to a trusted libgomo profile file. |
| `engine_arguments` | Arguments with GLib shell-style quoting. The application launches the program directly without a shell. |
| `engine_working_directory` | Directory in which the engine loads relative files. The default is the directory inherited from RANLS. |
| `stop_verb` | `STOP` by default. Select `YXSTOP` for a peer that requires it. |
| `stop_timeout_ms` | How long a stopped search may take to report its move before RANLS [checks on the engine](#slow-engines), 750 ms by default. The session clamps it to 50–30000 ms. |

The built-in Rapfi profile keeps `YXSHOWINFO` before `START`, the existing
time, node, thread and hash settings, and `SHOW_DETAIL 3` unless overridden.
It allows 20 PVs on supporting engines. RANLS accepts at most 99 rows.
Restricted analysis sends the requested root moves with `YXANALZ`. Rapfi
0.44.01 accepted those moves in testing. RANLS reports an unsupported
operation when it detects a 0.43.x banner. It never expands a restricted
search to the entire board. The first move of a game is requested with an empty
`BOARD` block, because Rapfi refuses `BEGIN` while it has stones from an earlier
position.

For basic play with a standard peer, set a turn time in milliseconds.

```text
!info set protocol_profile_path gomocup
!info set timeout_turn 300
!engine reload
```

This mode uses `START`, `INFO timeout_turn`, `INFO timeout_match`,
`INFO rule` and `BEGIN` or `BOARD`. If the engine may still have stones when
it is asked for the first move, RANLS sends `RESTART`, `START` and the settings
again before `BEGIN`. An engine that does not know `RESTART` may answer
`UNKNOWN`. The log counts that as an error, but the engine still moves.

A Rapfi depth setting cannot bound a standard peer. Analysis and Yixin database
commands require a capable peer. A basic peer cannot be told to stop. RANLS
discards its eventual move before sending the next request. If it never
replies, use `!engine reload` when you are ready to end the session.

## Add a command

Save the following as `/path/to/engine.ext` and substitute the real path
in the console. A profile with just these directives retains the Rapfi
search and configuration defaults.

```text
command estimate name=EVALUATE args=int until=custom:value
doc estimate Evaluate an integer
parse value regex="^VALUE ([0-9]+)$" fields=result:int
```

```text
!info set protocol_profile_path /path/to/engine.ext
!engine reload
!help
!estimate 5
```

This sends `EVALUATE 5`. A peer returning `VALUE 5` completes the command
and produces `value result=5` in the log. A non-integer argument fails
before any write. An awaited extension fails as busy during a search.
Add `force=yes` to the command definition to stop that search first.

Use lowercase command names distinct from built-ins and loaded `.ptc`
commands. The [library grammar](../third_party/libgomo/include/gomo/profile/loader.hpp)
also supports capabilities, requests, frames and mapped fields. CLI-only
directives and rules that capture terminal moves are rejected. An invalid
file produces a diagnostic. The last valid profile for that executable
stays active during a reload. With no previous profile, the session falls
back to the built-in Rapfi settings. Fix the file and reload again.

`cmake --install build --prefix <prefix>` installs the program in the prefix,
the two editable examples under `share/ranls-gui/profiles/`, and the MIT
license at `share/licenses/ranls-gui/libgomo-LICENSE`. Both defaults are
embedded. To change one, copy its `.ext` file and select the copy explicitly.

## Recover a session

Use `!send` for single raw lines. Send complete board blocks through
`DONE`. A raw `STOP` or `YXSTOP` cancels a partial block. The session
discards any late move from a stopped search before starting the next
one. RANLS never retries a move or mutation whose delivery is uncertain.
Recognized raw searches such as `!send BEGIN` follow the same recovery
rules as a move requested from the board. Their replies never place stones.
[PROTO-12](todo/PROTO-12-raw-search-commands.md) lists additional raw
commands whose searches the session cannot yet track.

Check the database before repeating an edit. Save important edits before
changing engines.

### Slow engines

An engine can stay silent for many seconds while it loads a database or
allocates its hash. RANLS keeps waiting and holds later commands in order.
A database query is the exception. After three seconds RANLS sends the next
command without waiting for the rows.

A bar above the board appears when a reply is late: as slow after the first
deadline, and as not responding after a second, longer one. A stopped search has
`stop_timeout_ms`, a search has its turn time plus three seconds, and a profile
command has three seconds. A search without a turn limit is never late, and
neither is a database query. The bar offers three actions.

- **Continue waiting** folds the bar and changes nothing else. Waiting commands
  keep their place.
- **Reload engine** ends the engine in the normal way, which includes saving, and
  starts it again. An engine that is stuck for good is ended within 15 seconds.
- **Force stop** ends the engine at once without saving. The log lists the
  database changes that were never sent. RANLS asks first if this engine has had
  a database open or if changes are still waiting.

For most engines RANLS waits for the move or the requested reply. Progress
lines and answers to `ABOUT` can arrive while the engine is still thinking.
If a stopped search stays silent, the log suggests `!engine reload`. RANLS
does not restart an unknown engine on its own.

Rapfi 0.43.01, 0.43.02 and 0.44.01 ignore `ABOUT` while thinking and print
the move before answering later questions. RANLS checks the startup banner
or a solicited identity reply and requires a successfully loaded profile with
analysis, stop support and the standard search encoder. A command-only
profile can qualify. A rejected profile, a conflicting identity or a
different version leaves the session waiting for the normal reply. Check a
new version for both properties before adding it to `RecoveryPolicy::rapfi`.

For these verified versions RANLS sends `ABOUT` at increasing intervals, up
to 30 seconds, while a move or profile command is overdue. Only a matching answer to a
later question can end the wait. Questions sent from the console, a
`.ptc` file or a profile also count. If an answer could be old, RANLS
asks again. Reload clears this evidence.

Stopping or reloading starts no new search, so it does not depend on the
verified versions. For any engine that consistently calls itself Rapfi,
RANLS lets the search end, sends the waiting database changes and checks
that they were saved before it closes the engine. Outside the verified
versions and profiles only a move shows that the search is over. If the
engine rejected the search and never moves, RANLS gives up after ten seconds
and reports the changes as not sent.

Another engine cannot show that a database opened. It gets the waiting changes
up to the next database switch and a command to save them. RANLS reports the
rest as not sent and the save as not confirmed.

Custom commands follow the same rules if they open, edit or save a database.
One that opens a database and edits it at once is reported as not sent, so
define two commands. A stop sends a custom setting only if a later change needs
it. The log names every custom command that was left out.

Automatic replacement is reserved for explicitly recognized disposable
peers. Only the test fixture currently qualifies. It must have acknowledged
startup with `OK`, stalled after a stop request and shown no sign of a
possible open database. A stoppable peer gets a second, longer wait. The
fresh child receives the settings and queued work that was never sent.

### Errors

A fatal protocol error or pipe failure closes the session. Check the log and
run `!engine reload`. To diagnose a platform regression, restart RANLS with
`RANLS_ENGINE_BACKEND=legacy` in the environment. This uses the previous
Rapfi request generators and parser with the bounded GIO transport. It
disables libgomo profile files. Unset the variable to restore the managed
session. The full pre-migration rollback revision is
`ef258ebe9fd8ada0ed6e93037ee99fdf14dbd051`.
