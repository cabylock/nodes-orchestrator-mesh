SHELL := /bin/bash

# ── Prerequisites ─────────────────────────────────────────────────────────────
prerequisite:
	curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
	cargo install espup 
	espup install 
	rustc --print target-list | grep esp # check if unstable esp targets are installed

# ── Workspace ──────────────────────────────────────────────────────────────────
check:
	cargo check 

fmt:
	cargo fmt 

clippy:
	cargo clippy 

# ── Dashboard (runs on host, not ESP32) ───────────────────────────────────────
dashboard-run:
	cd dashboard &&  cargo run

dashboard-check:
	cd dashboard && cargo check
