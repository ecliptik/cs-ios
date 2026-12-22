# Sourced by the build scripts (needs ROOT): the settings of one beta.
# BETA picks config/betas/$BETA.sh, default 61. BETA_DIR, CLIENT_SRC and
# APP_NAME in the environment still win over the file. The clients' sources are
# You supply these: CLIENTS is the folder that holds client61/src, client52/src.
BETA=${BETA:-61}
[ -f "$ROOT/config/betas/$BETA.sh" ] || {
    echo "unknown beta $BETA: no config/betas/$BETA.sh" >&2; exit 2; }
. "$ROOT/config/betas/$BETA.sh"
BETA_DIR=${BETA_DIR:-$BETA_DATA}
CLIENT_SRC=${CLIENT_SRC:-${CLIENTS:-$ROOT/clients}/$BETA_CLIENT/src}
NAME=${APP_NAME:-$BETA_NAME}
export BETA BETA_DIR CLIENT_SRC
