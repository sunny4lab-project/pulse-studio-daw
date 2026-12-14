set -eu
bin=$(realpath "$1")
mkdir -p "$2/home/.config"
cd "$2"
export HOME=$PWD/home XDG_CONFIG_HOME=$PWD/home/.config XDG_CACHE_HOME=$PWD/home/.cache
"$bin" "${3:---test-stems}" >run 2>&1 || { echo $? >status; exit 1; }
echo 0 >status
