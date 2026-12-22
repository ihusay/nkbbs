#!/bin/sh
# Assemble a site from the restored 2008 backup groups. The source is only read.
# Usage: import-legacy.sh RESTORED_DIR NEW_SITE_DIR
# Old programs, runtime state, logs and credentials are left behind on purpose.
set -eu
umask 077
src=$1 site=$2
[ "$(id -u)" != 0 ] || { echo 'Run as an unprivileged user.' >&2; exit 1; }
[ ! -e "$site" ] || { echo "$site already exists." >&2; exit 1; }
other=$src/other/home/bbs
mkdir "$site"
for f in .BOARDS .PASSWDS .badname .bad_email .bad_host .badwords .post .visitlog \
         .FRIENDTOP .FRIENDBADLIST .hushlogin ip.allow vipuser friendbook new_register \
         maxtoday bbsnet.ini issue Welcome Welcome2 Welcome.rec COPYING Version.Info \
         NOPOST.2 NOPOST.external etc vote bm bless help game recent_killed_id; do
    [ ! -e "$other/$f" ] || cp -a "$other/$f" "$site/"
done
mkdir -p "$site/bin" "$site/tmp" "$site/reclog" "$site/so"
: > "$site/.UTMP.lock"
pids=
for part in boards/home/bbs/boards digest/home/bbs/0Announce home/home/bbs/home mail/home/bbs/mail; do
    cp -a "$src/$part" "$site/" &
    pids="$pids $!"
done
for pid in $pids; do wait "$pid"; done
for letter in A B C D E F G H I J K L M N O P Q R S T U V W X Y Z; do
    mkdir -p "$site/home/$letter" "$site/mail/$letter"
done
touch "$site/.nkbbs-local"
echo "Imported into $site"
