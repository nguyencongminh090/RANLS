# One engine session for RANLS

As a player, I can switch positions during analysis, request a move, query
the database and restart the engine without losing the last valid update
or playing an old reply. My saved engine settings and console commands
continue to work.

As an engine author, I can describe a new command and its response in a
libgomo profile, see a useful error for a bad definition and use the command
from the console without rebuilding RANLS. My existing .ptc files still work.

As a maintainer, I can replay the same input against the protocol library
and the application. One component owns stdin, stdout and command completion.
The GTK layer receives the existing move, analysis, database and log signals.

See the [integration plan](planning.md) and [PROTO-11](../../docs/todo/PROTO-11-libgomo-integration.md).
