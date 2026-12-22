#!/bin/sh
# Run from bbssrc. All site data belongs to the user who runs this script.
set -eu
umask 077
action=$1
home=$2
build=$3
port=${4:-12345}
bind=${5:-127.0.0.1}
fail() { echo "$*" >&2; exit 1; }
[ "$(id -u)" != 0 ] || fail "Run the BBS as an unprivileged user."
if [ "$action" = install ] && [ ! -e "$home" ]; then
    tmp=$(mktemp -d "$home.tmp.XXXXXX")
    trap 'rm -rf -- "$tmp"' EXIT
    cp -R bbshome/. "$tmp/"
    (
        cd "$tmp"
        mv BOARDS .BOARDS
        mv badname .badname
        mv bad_email .bad_email
        touch .hushlogin .visitlog .UTMP.lock
        mkdir -p bm tmp reclog so home/G/guest mail/G/guest
        for letter in A B C D E F G H I J K L M N O P Q R S T U V W X Y Z; do
            mkdir -p "home/$letter" "mail/$letter"
        done
        for board in bbslists deleted junk newcomers notepad sysop syssecurity vote; do
            mkdir -p "boards/$board" "vote/$board"
        done
        mv movie.dir boards/notepad/.DIR
        mv movie.digest boards/notepad/.DIGEST
        n=1
        for stamp in 940902694 941325410 941325248 941655041; do
            mv "movie.$n" "boards/notepad/M.$stamp.A"
            mv "movie.$n.g" "boards/notepad/G.$stamp.A"
            n=$((n+1))
        done
    )
    guest=$PWD/$build/guest
    (cd "$tmp" && "$guest")
    touch "$tmp/.nkbbs-local"
    mv -T "$tmp" "$home"
    trap - EXIT
fi
[ -f "$home/.nkbbs-local" ] && [ -f "$home/.PASSWDS" ] || fail "No local installation at $home. Run make install in a fresh directory."
case "$action" in
    install|update)
        install -m 700 "$build/bbsd" "$home/bin/bbsd.new"
        if [ -f "$home/bin/bbsd" ]; then
            cp -p "$home/bin/bbsd" "$home/bin/bbsd.previous"
        fi
        mv "$home/bin/bbsd.new" "$home/bin/bbsd"
        exit 0 ;;
esac
cd "$home"
running() {
    pid=$(cat reclog/bbsd.pid 2>/dev/null || true)
    case "$pid" in ''|*[!0-9]*) return 1 ;; esac
    [ "/proc/$pid/cwd" -ef . ] && [ "$(cat "/proc/$pid/comm" 2>/dev/null)" = bbsd ]
}
case "$action" in
    start|run)
        if running; then fail "bbsd already running (pid $pid)"; fi
        if [ "$action" = run ]; then exec bin/bbsd -f "$port" "$bind"; fi
        nohup bin/bbsd -f "$port" "$bind" </dev/null >>reclog/console.log 2>&1 &
        server=$!
        for attempt in $(seq 1 50); do
            if running && [ "$pid" = "$server" ]; then
                echo "bbsd pid $pid on $bind:$port"
                exit 0
            fi
            kill -0 "$server" 2>/dev/null || break
            sleep .1
        done
        fail 'Start failed. Check reclog/bbsd.log and reclog/console.log.' ;;
    stop)
        if running; then
            kill -TERM "$pid"
            for attempt in $(seq 1 50); do
                running || exit 0
                sleep .1
            done
            fail 'bbsd did not stop'
        fi ;;
    status)
        running || fail 'bbsd stopped'
        echo "bbsd running (pid $pid)"
        ss -ltnp | grep -F "pid=$pid," ;;
    *) fail "Unknown action: $action" ;;
esac
