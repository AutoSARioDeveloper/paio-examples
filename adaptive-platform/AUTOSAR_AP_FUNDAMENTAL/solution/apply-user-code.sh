#!/bin/sh
# apply-user-code.sh - keeps the demo's user code across PARA code generation.
#
# PARA writes every file under code/<Machine>/ on each Code Generation, the AA sources
# ({Process}/src/**) included, so the user code written into them is overwritten. This
# folder keeps it:
#
#   solution/<Machine>/<path>             the user's version of every file the user changed
#                                          or added (same <path> as under code/<Machine>/)
#   solution/.generated/<Machine>/<path>  the generated file each changed file was edited from
#
# Commands (run from anywhere; the project is the folder above this script):
#   sh solution/apply-user-code.sh [apply]   copy the user code into code/ after a Code Generation
#   sh solution/apply-user-code.sh check     only report what apply would do
#   sh solution/apply-user-code.sh save      copy the files edited under code/ back into solution/
#   sh solution/apply-user-code.sh track <Machine>/<path>...
#                                             start keeping a generated file: take its generated
#                                             version as the baseline, before editing it
#
# apply copies a changed file only while the generator still writes the same file it was edited
# from (the GENERATED DATE line is ignored). When the generator writes something else (the design
# changed), apply copies nothing and names the file: merge it by hand (baseline, yours, new), then
# run "track" and "save" for it.
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
USER_DIR="$ROOT/solution"
BASE_DIR="$USER_DIR/.generated"
CODE_DIR="$ROOT/code"
WORK=$(mktemp -d "${TMPDIR:-/tmp}/user-code.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

# The file without its GENERATED DATE line (it changes on every generation).
normalized() {
    grep -v '^/// GENERATED DATE' "$1" > "$2" 2>/dev/null || true
}

same_content() {
    normalized "$1" "$WORK/a"
    normalized "$2" "$WORK/b"
    cmp -s "$WORK/a" "$WORK/b"
}

# Every kept file as <Machine>/<path>, one per line.
kept_files() {
    for machine_dir in "$USER_DIR"/*/; do
        [ -d "$machine_dir" ] || continue
        machine=$(basename "$machine_dir")
        (cd "$machine_dir" && find . -type f | sed "s|^\./|$machine/|")
    done | sort
}

# One line per kept file: <status> <Machine>/<path>
#   applied   the code/ file already holds the user version
#   copy      the code/ file is the generated baseline (or absent, for a user-owned file)
#   conflict  the code/ file is neither: the generator output changed
plan() {
    kept_files | while IFS= read -r rel; do
        mine="$USER_DIR/$rel"
        target="$CODE_DIR/$rel"
        base="$BASE_DIR/$rel"
        if [ -f "$base" ]; then
            if [ ! -f "$target" ]; then
                echo "conflict $rel"
            elif same_content "$target" "$mine"; then
                echo "applied $rel"
            elif same_content "$target" "$base"; then
                echo "copy $rel"
            else
                echo "conflict $rel"
            fi
        elif [ -f "$target" ] && cmp -s "$target" "$mine"; then
            echo "applied $rel"
        else
            echo "copy $rel"
        fi
    done
}

report() {
    while IFS=' ' read -r status rel; do
        case "$status" in
        applied) echo "  already applied  code/$rel" ;;
        copy) echo "  to apply         code/$rel" ;;
        conflict) echo "  CONFLICT         code/$rel (the generator output changed: merge by hand)" ;;
        esac
    done < "$WORK/plan"
}

command=${1:-apply}
case "$command" in
apply | check)
    plan > "$WORK/plan"
    report
    if grep -q '^conflict ' "$WORK/plan"; then
        echo "apply-user-code: nothing copied; resolve the conflicts above first."
        exit 1
    fi
    if [ "$command" = check ]; then
        exit 0
    fi
    copied=0
    while IFS=' ' read -r status rel; do
        if [ "$status" = copy ]; then
            mkdir -p "$(dirname "$CODE_DIR/$rel")"
            cp "$USER_DIR/$rel" "$CODE_DIR/$rel"
            copied=$((copied + 1))
        fi
    done < "$WORK/plan"
    echo "apply-user-code: $copied file(s) copied into code/."
    ;;
save)
    saved=0
    kept_files > "$WORK/files"
    while IFS= read -r rel; do
        if [ -f "$CODE_DIR/$rel" ] && ! cmp -s "$CODE_DIR/$rel" "$USER_DIR/$rel"; then
            cp "$CODE_DIR/$rel" "$USER_DIR/$rel"
            echo "  saved  code/$rel"
            saved=$((saved + 1))
        fi
    done < "$WORK/files"
    echo "apply-user-code: $saved file(s) saved into solution/."
    ;;
track)
    shift
    if [ $# -eq 0 ]; then
        echo "usage: sh solution/apply-user-code.sh track <Machine>/<path>..."
        exit 2
    fi
    for rel in "$@"; do
        if [ ! -f "$CODE_DIR/$rel" ]; then
            echo "apply-user-code: code/$rel does not exist"
            exit 1
        fi
        mkdir -p "$(dirname "$BASE_DIR/$rel")" "$(dirname "$USER_DIR/$rel")"
        cp "$CODE_DIR/$rel" "$BASE_DIR/$rel"
        cp "$CODE_DIR/$rel" "$USER_DIR/$rel"
        echo "  tracking  code/$rel"
    done
    ;;
*)
    echo "usage: sh solution/apply-user-code.sh [apply|check|save|track <Machine>/<path>...]"
    exit 2
    ;;
esac
