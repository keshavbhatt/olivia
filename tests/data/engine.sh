#!/bin/sh
# Stands in for the playback engine in the tests: answers by the song it is asked for, and
# writes down each start.
for last; do :; done
id="${last##*=}"
echo "$id" >> "$(dirname "$0")/asked"
case "$id" in
    refused*) echo "ERROR: Sign in to confirm you're not a bot" >&2; exit 1 ;;
    gone*) echo "ERROR: Video unavailable" >&2; exit 1 ;;
    slow*) sleep 20 ;;
esac
echo "{\"url\":\"https://example.com/$id?expire=${EXPIRE:-4000000000}\",\"http_headers\":{\"User-Agent\":\"UA\"},\"available_at\":1700000000}"
