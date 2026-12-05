#!/usr/bin/env bash

set -euo pipefail

# Build and deploy the browser IDE to an Apache server.
# Override these variables when needed, for example:
#   REMOTE_HOST=pi@192.168.50.53 ./deploy-browser-ide.sh

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REMOTE_HOST="${REMOTE_HOST:-dviroel@192.168.50.53}"
REMOTE_STAGING="${REMOTE_STAGING:-/tmp/microblocks}"
REMOTE_DOCUMENT_ROOT="${REMOTE_DOCUMENT_ROOT:-/var/www/microblocks}"

if ! command -v emcc >/dev/null 2>&1; then
	printf 'Error: emcc is not installed or is not on PATH.\n' >&2
	exit 1
fi

for command_name in rsync ssh; do
	if ! command -v "$command_name" >/dev/null 2>&1; then
		printf 'Error: required command not found: %s\n' "$command_name" >&2
		exit 1
	fi
done

printf 'Building browser IDE...\n'
(cd "$REPO_ROOT/chromeApp/emscripten" && ./buildEmcc.sh)

printf 'Copying browser files to %s:%s...\n' "$REMOTE_HOST" "$REMOTE_STAGING"
ssh "$REMOTE_HOST" "mkdir -p '$REMOTE_STAGING'"
rsync -az --delete \
	"$REPO_ROOT/chromeApp/webapp/" \
	"$REMOTE_HOST:$REMOTE_STAGING/"

printf 'Updating Apache document root...\n'
changed="$({
	ssh "$REMOTE_HOST" "command -v rsync >/dev/null || { echo 'Error: rsync is not installed on the remote host.' >&2; exit 1; }"
	ssh -t "$REMOTE_HOST" "sudo mkdir -p '$REMOTE_DOCUMENT_ROOT'"
	ssh -t "$REMOTE_HOST" "sudo rsync -a --delete --itemize-changes '$REMOTE_STAGING/' '$REMOTE_DOCUMENT_ROOT/'"
} | tee /tmp/microblocks-deploy-changes.$$ | grep -E '^[<>c\*].*[[:space:]][^[:space:]]' || true)"
rm -f /tmp/microblocks-deploy-changes.$$

if [ -n "$changed" ]; then
	printf 'Files changed; restarting Apache...\n'
	ssh -t "$REMOTE_HOST" "sudo systemctl restart apache2 2>/dev/null || sudo systemctl restart httpd"
else
	printf 'No deployed files changed; Apache restart not needed.\n'
fi

printf 'Deployment complete.\n'
