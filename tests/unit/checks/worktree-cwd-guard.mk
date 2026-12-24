# #2492: cleanup refuses to remove the directory the caller is standing in.
# Builds a throwaway repo/worktrees; compares real paths, not glob strings.
check-worktree-cwd-guard:
	@bash ./worktree_cwd_guard_control.sh
