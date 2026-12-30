# Runs a test script as soon as nobody uses the computer: idle.sh SECONDS script.ps1 args. Gives up after SECONDS.
end=$((SECONDS + $1)); shift
while :; do
  out=$(timeout 170 powershell -NoProfile -STA -ExecutionPolicy Bypass -File "$@" 2>&1 | cut -c1-300)
  case "$out" in *'somebody is using'*) [ $SECONDS -ge $end ] && { echo "$out"; exit 3; }; sleep 3;; *) echo "$out"; exit;; esac
done
