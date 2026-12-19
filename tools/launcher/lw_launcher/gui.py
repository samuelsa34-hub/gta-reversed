"""Small Tkinter window over the same operations as the command line.

Started when the launcher runs without arguments. Long operations run on a
worker thread; results are posted back to the Tk thread.
"""
from __future__ import annotations

import io
import queue
import threading


def run() -> int:
    import tkinter as tk
    from tkinter import filedialog, messagebox, simpledialog

    from .cli import load_config, main, save_config

    root = tk.Tk()
    root.title("Living World Launcher")
    root.geometry("720x460")
    events: queue.Queue = queue.Queue()
    cfg = load_config()
    game_var = tk.StringVar(value=cfg.get("game", ""))

    top = tk.Frame(root)
    top.pack(fill="x", padx=10, pady=8)
    tk.Label(top, text="GTA San Andreas folder:").pack(side="left")
    tk.Entry(top, textvariable=game_var).pack(side="left", fill="x", expand=True, padx=6)

    def browse():
        exe = filedialog.askopenfilename(title="Select gta_sa.exe", filetypes=[("gta_sa.exe", "gta_sa.exe")])
        if exe:
            game_var.set(exe)

    tk.Button(top, text="Browse…", command=browse).pack(side="left")
    log = tk.Text(root, height=18, state="disabled", wrap="word")
    log.pack(fill="both", expand=True, padx=10)
    buttons = tk.Frame(root)
    buttons.pack(fill="x", padx=10, pady=8)

    def write(text: str):
        log.configure(state="normal")
        log.insert("end", text.rstrip() + "\n")
        log.see("end")
        log.configure(state="disabled")

    def command(*cmd: str, confirm: str | None = None):
        if confirm and not messagebox.askyesno("Living World Launcher", confirm):
            return
        game = game_var.get().strip()
        if not game:
            messagebox.showwarning("Living World Launcher", "Choose the GTA San Andreas folder first.")
            return

        def work():
            buf = io.StringIO()
            code = main(["--game", game, *cmd], out=buf)
            events.put((cmd[0], code, buf.getvalue()))

        write(f"> {' '.join(cmd)}")
        threading.Thread(target=work, daemon=True).start()

    def restore():
        backup = simpledialog.askstring("Restore", "Backup id (empty = latest):", parent=root)
        if backup is None:
            return
        command("restore", *([backup] if backup.strip() else []),
                confirm="Restore the selected backup over the current engine files?")

    for label, action in (
        ("Status", lambda: command("status")),
        ("Install / update", lambda: command("update", confirm="Download and install the latest CI-validated build? Current files are backed up first.")),
        ("Verify files", lambda: command("verify")),
        ("Backups", lambda: command("backups")),
        ("Restore…", restore),
        ("Uninstall", lambda: command("uninstall", confirm="Remove the engine files? A backup is kept.")),
        ("Launch GTA SA", lambda: command("launch")),
        ("Launch (safe mode)", lambda: command("launch", "--safe-mode")),
    ):
        tk.Button(buttons, text=label, command=action).pack(side="left", padx=3)

    def poll():
        while not events.empty():
            name, code, text = events.get()
            write(text or f"{name}: exit {code}")
        root.after(150, poll)

    def on_close():
        cfg.update(load_config())
        if game_var.get().strip():
            cfg["game"] = game_var.get().strip()
        save_config(cfg)
        root.destroy()

    root.protocol("WM_DELETE_WINDOW", on_close)
    write("Builds offered here passed CI on GitHub. That is not an in-game validation.")
    root.after(150, poll)
    root.mainloop()
    return 0
