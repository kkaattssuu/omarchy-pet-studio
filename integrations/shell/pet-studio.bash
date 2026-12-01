# Omarchy Pet Studio long-command tracking.
#
# Sourced from ~/.bashrc by `omarchy-pet-studio hooks install shell`, which
# installs this file to
#   ${XDG_DATA_HOME:-~/.local/share}/omarchy-pet-studio/shell/pet-studio.bash
# Source it directly if you prefer to manage the block yourself.
#
# Only interactive commands that take longer than PET_STUDIO_MIN_SECONDS
# (default 15) are reported. Interactive TUIs and agent CLIs are skipped.

__pet_studio_enabled() {
  case $- in *i*) ;; *) return 1 ;; esac
  command -v omarchy-pet-studio >/dev/null 2>&1
}
__pet_studio_ignore() {
  case "${1##*/}" in
    nvim|vim|vi|nano|emacs|less|more|man|btop|htop|top|tmux|herdr|ssh|mosh|claude|codex|opencode|agy|pi|omarchy-pet-studio|pet-studio|watch|tail) return 0 ;;
  esac
  case "$1" in
    *omarchy-pet-studio*) return 0 ;;
  esac
  return 1
}
__pet_studio_debug() {
  [ -n "${COMP_LINE:-}" ] && return
  case "$BASH_COMMAND" in
    __pet_studio_*|PROMPT_COMMAND*) return ;;
  esac
  __pet_studio_start="${EPOCHREALTIME:-}"
  __pet_studio_cmd="$BASH_COMMAND"
}
__pet_studio_prompt() {
  local status=$?
  local start="${__pet_studio_start:-}"
  local cmd="${__pet_studio_cmd:-}"
  __pet_studio_start=""
  __pet_studio_cmd=""
  [ -n "$start" ] && [ -n "$cmd" ] || return 0
  local now="${EPOCHREALTIME:-}"
  [ -n "$now" ] || return 0
  local ms=$(( (${now/./} - ${start/./}) / 1000 ))
  local min="${PET_STUDIO_MIN_SECONDS:-15}"
  (( ms >= min * 1000 )) || return 0
  __pet_studio_ignore "$cmd" && return 0
  ( omarchy-pet-studio report --label "$cmd" --duration-ms "$ms" --exit "$status" \
      --pid "$$" --project "${PWD##*/}" >/dev/null 2>&1 & )
}
if __pet_studio_enabled; then
  case ";${PROMPT_COMMAND:-};" in
    *";__pet_studio_prompt;"*) ;;
    *) PROMPT_COMMAND="__pet_studio_prompt${PROMPT_COMMAND:+;$PROMPT_COMMAND}" ;;
  esac
  trap '__pet_studio_debug' DEBUG
fi
