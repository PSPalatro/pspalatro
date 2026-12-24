# #2680: debug_log_memory must not emit the fabricated total_kb field.
check-memory-log-fields:
	@python3 ./check_memory_log_fields.py
