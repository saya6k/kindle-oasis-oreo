#!/bin/bash
set -euo pipefail
PORT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROJECT_ROOT="$(cd "$PORT_ROOT/.." && pwd)"
export LIMA_HOME="$PROJECT_ROOT/work/vm"
LIMACTL="${LIMACTL:-/opt/homebrew/bin/limactl}"
case "${1:-status}" in
  start)
    if [[ -f "$LIMA_HOME/duet/lima.yaml" ]]; then
      exec "$LIMACTL" start --tty=false duet
    fi
    VM_CONFIG="$PROJECT_ROOT/work/android-port/build-vm.generated.yaml"
    python3 "$PORT_ROOT/tools/render-vm-config.py" --output "$VM_CONFIG"
    exec "$LIMACTL" start --name=duet --tty=false "$VM_CONFIG"
    ;;
  stop)
    exec "$LIMACTL" stop duet
    ;;
  status)
    exec "$LIMACTL" list duet
    ;;
  shell)
    shift
    exec "$LIMACTL" shell duet "$@"
    ;;
  *)
    echo 'Usage: vm.sh {start|stop|status|shell [command...]}' >&2
    exit 2
    ;;
esac
