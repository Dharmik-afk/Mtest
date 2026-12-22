#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
VERSION_FILE="$ROOT_DIR/VERSION"

usage() {
    cat <<'EOF'
Usage: scripts/bump_version.sh <command> [options]

Commands:
  major           Increment MAJOR and reset MINOR.PATCH to 0.0
  minor           Increment MINOR and reset PATCH to 0
  patch           Increment PATCH
  set <X.Y.Z>     Set an explicit MAJOR.MINOR.PATCH version
  <X.Y.Z>         Shorthand for 'set <X.Y.Z>'
  --current       Print the current version from VERSION and exit

Options:
  --dry-run       Show the version change without modifying any files
  --sync-docs     Also update vX.Y.Z references in README.md and AGENTS.md
  -h, --help      Show this help message
EOF
}

is_valid_uint() {
    case "$1" in
        "") return 1 ;;
        0) return 0 ;;
        0*) return 1 ;;
        *[!0-9]*) return 1 ;;
        *) return 0 ;;
    esac
}

parse_semver() {
    _raw=$1
    _maj=${_raw%%.*}
    _rest=${_raw#*.}
    if [ "$_rest" = "$_raw" ]; then
        return 1
    fi
    _min=${_rest%%.*}
    _pat=${_rest#*.}
    if [ "$_pat" = "$_rest" ]; then
        return 1
    fi
    case "$_pat" in
        *.*) return 1 ;;
    esac
    is_valid_uint "$_maj" || return 1
    is_valid_uint "$_min" || return 1
    is_valid_uint "$_pat" || return 1
    return 0
}

if [ ! -f "$VERSION_FILE" ]; then
    printf 'error: VERSION file not found at %s\n' "$VERSION_FILE" >&2
    exit 1
fi

CURRENT_RAW=$(tr -d ' \t\r\n' < "$VERSION_FILE")
if ! parse_semver "$CURRENT_RAW"; then
    printf 'error: invalid current VERSION value "%s" (expected MAJOR.MINOR.PATCH)\n' "$CURRENT_RAW" >&2
    exit 1
fi
CUR_MAJ=$_maj
CUR_MIN=$_min
CUR_PAT=$_pat

if [ $# -eq 0 ]; then
    usage >&2
    exit 2
fi

CMD=""
EXPLICIT_VER=""
DRY_RUN=0
SYNC_DOCS=0

while [ $# -gt 0 ]; do
    case "$1" in
        -h|--help)
            usage
            exit 0
            ;;
        --current)
            if [ -n "$CMD" ]; then
                printf 'error: --current cannot be combined with "%s"\n' "$CMD" >&2
                exit 2
            fi
            CMD="current"
            ;;
        --dry-run)
            DRY_RUN=1
            ;;
        --sync-docs)
            SYNC_DOCS=1
            ;;
        major|minor|patch)
            if [ -n "$CMD" ]; then
                printf 'error: multiple commands specified ("%s" and "%s")\n' "$CMD" "$1" >&2
                exit 2
            fi
            CMD=$1
            ;;
        set)
            if [ -n "$CMD" ]; then
                printf 'error: multiple commands specified ("%s" and "%s")\n' "$CMD" "$1" >&2
                exit 2
            fi
            shift
            if [ $# -eq 0 ]; then
                printf 'error: "set" requires a MAJOR.MINOR.PATCH argument\n' >&2
                exit 2
            fi
            CMD="set"
            EXPLICIT_VER=$1
            ;;
        -*)
            printf 'error: unknown option "%s"\n' "$1" >&2
            exit 2
            ;;
        *)
            if [ -n "$CMD" ]; then
                printf 'error: unexpected argument "%s"\n' "$1" >&2
                exit 2
            fi
            CMD="set"
            EXPLICIT_VER=$1
            ;;
    esac
    shift
done

if [ -z "$CMD" ]; then
    usage >&2
    exit 2
fi

if [ "$CMD" = "current" ]; then
    printf '%s\n' "$CURRENT_RAW"
    exit 0
fi

case "$CMD" in
    major)
        NEXT_VER="$((CUR_MAJ + 1)).0.0"
        ;;
    minor)
        NEXT_VER="${CUR_MAJ}.$((CUR_MIN + 1)).0"
        ;;
    patch)
        NEXT_VER="${CUR_MAJ}.${CUR_MIN}.$((CUR_PAT + 1))"
        ;;
    set)
        if ! parse_semver "$EXPLICIT_VER"; then
            printf 'error: invalid version "%s" (expected strict MAJOR.MINOR.PATCH without leading zeros or "v" prefix)\n' "$EXPLICIT_VER" >&2
            exit 1
        fi
        NEXT_VER="$EXPLICIT_VER"
        ;;
esac

if [ "$DRY_RUN" -eq 1 ]; then
    printf '[dry-run] %s -> %s\n' "$CURRENT_RAW" "$NEXT_VER"
    if [ "$SYNC_DOCS" -eq 1 ]; then
        printf '[dry-run] would also sync v%s -> v%s in README.md and AGENTS.md\n' "$CURRENT_RAW" "$NEXT_VER"
    fi
    exit 0
fi

printf '%s\n' "$NEXT_VER" > "$VERSION_FILE"
printf 'Updated VERSION: %s -> %s\n' "$CURRENT_RAW" "$NEXT_VER"

if [ "$SYNC_DOCS" -eq 1 ]; then
    README_FILE="$ROOT_DIR/README.md"
    if [ -f "$README_FILE" ]; then
        awk -v old="GIT_TAG        v$CURRENT_RAW" -v new="GIT_TAG        v$NEXT_VER" '
            {
                idx = index($0, old)
                if (idx > 0) {
                    $0 = substr($0, 1, idx - 1) new substr($0, idx + length(old))
                }
                print
            }
        ' "$README_FILE" > "$README_FILE.tmp"
        mv "$README_FILE.tmp" "$README_FILE"
    fi

    AGENTS_FILE="$ROOT_DIR/AGENTS.md"
    if [ -f "$AGENTS_FILE" ]; then
        awk -v old="\`mtest\` (v$CURRENT_RAW)" -v new="\`mtest\` (v$NEXT_VER)" '
            {
                idx = index($0, old)
                if (idx > 0) {
                    $0 = substr($0, 1, idx - 1) new substr($0, idx + length(old))
                }
                print
            }
        ' "$AGENTS_FILE" > "$AGENTS_FILE.tmp"
        mv "$AGENTS_FILE.tmp" "$AGENTS_FILE"
    fi
    printf 'Synced documentation references to v%s\n' "$NEXT_VER"
fi

printf 'Next: rebuild with CMake (VERSION change triggers automatic reconfigure) and tag v%s when ready.\n' "$NEXT_VER"
