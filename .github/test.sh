#!/bin/sh
# Runs the tests. Failures also go to the annotations, which are readable without signing in.
export QT_LOGGING_TO_CONSOLE=1
ctest --test-dir "$1" --output-on-failure > "$1/tests.txt" 2>&1
code=$?
cat "$1/tests.txt"
if [ $code -ne 0 ]; then
    echo "::error::$(ffmpeg -version | head -1) $(grep -A6 -E 'FAIL!|QFATAL|Exception|rror while' "$1/tests.txt" | head -40 | awk '{printf "%s%%0A", $0}')"
fi
exit $code
