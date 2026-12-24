# #2491: refuse to dispatch (automatic or manual) into a worktree whose session
# is still live; an errored/dead session is allowed. Runs hermetically against a
# local herdr stub and temp directories.
check-dispatch-live-session:
	@python3 ./dispatch_live_session_control.py
