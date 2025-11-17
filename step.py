import queue
import threading
import time
import tkinter as tk
from tkinter import messagebox, scrolledtext, ttk
from typing import Optional

import serial
import serial.tools.list_ports


class StepperController:
    """Simple Tk based UI for driving a stepper controller over a serial port."""

    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.root.title("步进电机上位机控制")
        self.root.geometry("500x650")
        self.root.resizable(False, False)

        self.ser: Optional[serial.Serial] = None
        self.rx_queue: queue.Queue = queue.Queue()
        self.connected = False

        self._build_ui()
        self.update_ports()

        # Start queue processor so log window stays responsive.
        self.process_queue()

    def _build_ui(self) -> None:
        # Ensure the custom button styles exist before they are referenced.
        style = ttk.Style()
        try:
            style.theme_use("clam")
        except tk.TclError:
            pass  # Stick with whoever is available on the platform.

        base_button = {"font": ("Arial", 12), "padding": (10, 5)}
        style.configure("Accent.TButton", **base_button, foreground="white", background="#1E90FF")
        style.map(
            "Accent.TButton",
            background=[("pressed", "#1874CD"), ("active", "#1C86EE")],
            foreground=[("disabled", "#B0B0B0")],
        )
        style.configure("Danger.TButton", **base_button, foreground="white", background="#C0392B")
        style.map(
            "Danger.TButton",
            background=[("pressed", "#922B21"), ("active", "#A93226")],
            foreground=[("disabled", "#B0B0B0")],
        )

        title_label = ttk.Label(self.root, text="步进电机控制面板", font=("Arial", 16, "bold"))
        title_label.pack(pady=10)

        conn_frame = ttk.LabelFrame(self.root, text="串口连接", padding=10)
        conn_frame.pack(fill=tk.X, padx=20, pady=5)

        ttk.Label(conn_frame, text="串口端口:").grid(row=0, column=0, sticky=tk.W)
        self.port_var = tk.StringVar()
        self.port_combo = ttk.Combobox(conn_frame, textvariable=self.port_var, width=15, state="readonly")
        self.port_combo.grid(row=0, column=1, padx=(5, 10), pady=5)

        ttk.Label(conn_frame, text="波特率:").grid(row=0, column=2, sticky=tk.W)
        self.baud_var = tk.StringVar(value="115200")
        baud_combo = ttk.Combobox(
            conn_frame,
            textvariable=self.baud_var,
            values=["9600", "19200", "38400", "57600", "115200"],
            width=10,
            state="readonly",
        )
        baud_combo.grid(row=0, column=3, padx=5, pady=5)

        self.connect_btn = ttk.Button(conn_frame, text="连接", command=self.toggle_connection, width=10)
        self.connect_btn.grid(row=0, column=4, padx=10, pady=5)

        self.refresh_btn = ttk.Button(conn_frame, text="刷新端口", command=self.update_ports, width=10)
        self.refresh_btn.grid(row=0, column=5, padx=5, pady=5)

        control_frame = ttk.LabelFrame(self.root, text="电机控制", padding=20)
        control_frame.pack(fill=tk.X, padx=20, pady=10)

        ttk.Label(control_frame, text="移动距离 (mm):", font=("Arial", 12)).pack(pady=(0, 5))

        dist_frame = ttk.Frame(control_frame)
        dist_frame.pack(pady=5)

        self.dist_var = tk.StringVar(value="10.0")
        dist_entry = ttk.Entry(dist_frame, textvariable=self.dist_var, width=12, font=("Arial", 12))
        dist_entry.pack(side=tk.LEFT)
        dist_entry.focus_set()

        ttk.Label(dist_frame, text="mm", font=("Arial", 12)).pack(side=tk.LEFT, padx=(5, 20))

        btn_frame = ttk.Frame(control_frame)
        btn_frame.pack(pady=10)

        self.forward_btn = ttk.Button(
            btn_frame,
            text="🚀 前进",
            command=lambda: self.send_cmd("forward"),
            style="Accent.TButton",
            width=12,
            state=tk.DISABLED,
        )
        self.forward_btn.pack(side=tk.LEFT, padx=10)

        self.backward_btn = ttk.Button(
            btn_frame,
            text="🔙 后退",
            command=lambda: self.send_cmd("backward"),
            style="Danger.TButton",
            width=12,
            state=tk.DISABLED,
        )
        self.backward_btn.pack(side=tk.LEFT, padx=10)

        self.status_var = tk.StringVar(value="未连接")
        self.status_label = ttk.Label(
            control_frame,
            textvariable=self.status_var,
            font=("Arial", 10, "bold"),
            foreground="red",
        )
        self.status_label.pack(pady=10)

        log_frame = ttk.LabelFrame(self.root, text="通信日志", padding=10)
        log_frame.pack(fill=tk.BOTH, expand=True, padx=20, pady=10)

        self.log_text = scrolledtext.ScrolledText(log_frame, height=15, font=("Consolas", 9))
        self.log_text.pack(fill=tk.BOTH, expand=True)

        ttk.Button(log_frame, text="清空日志", command=self.clear_log).pack(pady=5)

    def update_ports(self) -> None:
        """刷新可用串口列表"""
        ports = [port.device for port in serial.tools.list_ports.comports()]
        self.port_combo["values"] = ports
        if ports:
            self.port_var.set(ports[0])
        self.log_message(f"刷新端口: {len(ports)} 个可用")

    def toggle_connection(self) -> None:
        if not self.connected:
            self.connect()
        else:
            self.disconnect()

    def connect(self) -> None:
        port = self.port_var.get()
        if not port:
            messagebox.showerror("错误", "请选择串口端口!")
            return

        try:
            baud = int(self.baud_var.get())
            self.ser = serial.Serial(port, baud, timeout=0.5)
            time.sleep(0.5)
            self.connected = True

            self.connect_btn.config(text="断开")
            self.status_var.set("已连接")
            self.status_label.config(foreground="green")
            self.log_message(f"✅ 连接成功: {port} @ {baud}bps")

            self.forward_btn.config(state="normal")
            self.backward_btn.config(state="normal")

            self.clear_log()
            self.ser.write(b"forward 0\r\n")
        except Exception as exc:
            messagebox.showerror("连接失败", f"错误: {exc}")
            self.log_message(f"❌ 连接失败: {exc}")

    def disconnect(self) -> None:
        if self.ser and self.ser.is_open:
            self.ser.close()
        self.connected = False
        self.connect_btn.config(text="连接")
        self.status_var.set("未连接")
        self.status_label.config(foreground="red")
        self.log_message("🔌 已断开连接")

        self.forward_btn.config(state="disabled")
        self.backward_btn.config(state="disabled")

    def send_cmd(self, direction: str) -> None:
        if not self.connected:
            messagebox.showwarning("警告", "请先连接串口!")
            return

        try:
            dist = float(self.dist_var.get())
            if dist <= 0:
                messagebox.showerror("错误", "距离必须大于0!")
                return

            cmd = f"{direction} {dist:.1f}\r\n"
            assert self.ser is not None
            self.ser.write(cmd.encode("utf-8"))
            self.log_message(f"📤 发送: {cmd.strip()}")
        except ValueError:
            messagebox.showerror("错误", "请输入有效的距离数值!")
        except Exception as exc:
            self.log_message(f"❌ 发送失败: {exc}")

    def log_message(self, msg: str) -> None:
        timestamp = time.strftime("%H:%M:%S")
        self.rx_queue.put(f"[{timestamp}] {msg}\n")

    def process_queue(self) -> None:
        try:
            while True:
                msg = self.rx_queue.get_nowait()
                self.log_text.insert(tk.END, msg)
                self.log_text.see(tk.END)
        except queue.Empty:
            pass

        self.root.after(100, self.process_queue)

    def clear_log(self) -> None:
        self.log_text.delete(1.0, tk.END)

    def receive_loop(self) -> None:
        while self.connected and self.ser and self.ser.is_open:
            try:
                if self.ser.in_waiting:
                    data = self.ser.readline().decode("utf-8", errors="ignore").rstrip()
                    if data:
                        self.log_message(f"📥 接收: {data}")
            except Exception as exc:
                self.log_message(f"接收错误: {exc}")
                time.sleep(0.1)

    def on_closing(self) -> None:
        self.disconnect()
        self.root.destroy()


def main() -> None:
    root = tk.Tk()
    app = StepperController(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    threading.Thread(target=app.receive_loop, daemon=True).start()
    root.mainloop()


if __name__ == "__main__":
    main()
