#!/bin/sh
set -eu
umask 077
: "${PGHOST:?set dedicated connection via libpq and protected pgpass}"
: "${BACKUP_DIR:?mount encrypted backup target}"
: "${STORAGE_REMOTE:?configure restricted rclone S3 remote}"
stamp=$(date -u +%Y%m%dT%H%M%SZ)
dest="$BACKUP_DIR/$stamp"
mkdir "$dest"
pg_dump --format=custom --no-owner --file="$dest/database.dump"
pg_restore --list "$dest/database.dump" >/dev/null
for bucket in media installers; do
 rclone copy "$STORAGE_REMOTE:$bucket" "$dest/$bucket"
 rclone check "$STORAGE_REMOTE:$bucket" "$dest/$bucket"
done
touch "$dest/complete"
