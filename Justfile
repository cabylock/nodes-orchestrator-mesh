
prerequisite:
	curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
	cargo install espup
	cargo install just
	cargo install ldproxy
	espup install
	rustc --print target-list | grep esp



# ── Workspace ──────────────────────────────────────────────────────────────────
check:
	cargo check

fmt:
	cargo fmt

clippy:
	cargo clippy


build pkg:
   cd apps/{{pkg}} && cargo build

run pkg:
    cd apps/{{pkg}} && cargo run

# Nạp firmware ESP32 (giữ BOOT + RESET trước khi chạy)
flash pkg:
    cd apps/{{pkg}} && cargo espflash flash --monitor --partition-table partitions.csv

erase pkg:
    cd apps/{{pkg}} && cargo espflash erase-flash

clean pkg:
   cd apps/{{pkg}} && cargo clean