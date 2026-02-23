import csv
import requests
import tkinter as tk
from tkinter import ttk, messagebox, filedialog

from matplotlib.figure import Figure
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg, NavigationToolbar2Tk


URL = "https://api.open-meteo.com/v1/forecast"


def get_now_and_next_hours(
    lat: float,
    lon: float,
    forecast_points: int = 12,
    step_hours: int = 2,
    tz: str = "auto"
) -> dict:
    total_forecast_hours = forecast_points * step_hours

    params = {
        "latitude": lat,
        "longitude": lon,
        "timezone": tz,
        "timeformat": "iso8601",
        "current": "temperature_2m,relative_humidity_2m,pressure_msl,surface_pressure",
        "hourly": "temperature_2m,relative_humidity_2m,pressure_msl,surface_pressure",
        "forecast_hours": int(total_forecast_hours),
        "past_hours": 0
    }

    r = requests.get(URL, params=params, timeout=20)
    r.raise_for_status()
    data = r.json()

    cur = data.get("current", {}) or {}
    hourly = data.get("hourly", {}) or {}

    out = {
        "timezone": data.get("timezone"),
        "latitude": data.get("latitude"),
        "longitude": data.get("longitude"),
        "current": {
            "time": cur.get("time"),
            "temperature_2m": cur.get("temperature_2m"),
            "relative_humidity_2m": cur.get("relative_humidity_2m"),
            "pressure_msl": cur.get("pressure_msl"),
            "surface_pressure": cur.get("surface_pressure"),
        },
        "forecast": []
    }

    times = hourly.get("time", []) or []
    t2m = hourly.get("temperature_2m", []) or []
    rh2m = hourly.get("relative_humidity_2m", []) or []
    pmsl = hourly.get("pressure_msl", []) or []
    psfc = hourly.get("surface_pressure", []) or []

    available = min(len(times), len(t2m), len(rh2m), len(pmsl), len(psfc))

    count = 0
    for i in range(0, available, step_hours):
        out["forecast"].append({
            "time": times[i],
            "temperature_2m": t2m[i],
            "relative_humidity_2m": rh2m[i],
            "pressure_msl": pmsl[i],
            "surface_pressure": psfc[i],
        })
        count += 1
        if count >= forecast_points:
            break

    return out


class MeteoApp:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title("🌦️ MeteoApp - Consulta Meteorológica (Open-Meteo)")
        self.root.geometry("1120x760")
        self.root.minsize(980, 680)

        self.result_data = None  # guarda último resultado para copiar/exportar/graficar

        # Paleta de cores (tema dark azul)
        self.colors = {
            "bg": "#0f172a",       # slate-900
            "panel": "#1e293b",    # slate-800
            "panel2": "#111827",   # gray-900
            "card": "#1f2937",     # gray-800
            "text": "#e5e7eb",     # gray-200
            "muted": "#94a3b8",    # slate-400
            "accent": "#38bdf8",   # sky-400
            "green": "#22c55e",
            "orange": "#f59e0b",
            "red": "#ef4444",
            "purple": "#a855f7"
        }

        self.root.configure(bg=self.colors["bg"])

        self._configure_ttk_styles()

        # Layout principal
        self.root.columnconfigure(0, weight=1)
        self.root.rowconfigure(1, weight=1)

        self._build_header()
        self._build_body()

    # =========================
    # ESTILO
    # =========================
    def _configure_ttk_styles(self):
        style = ttk.Style()
        try:
            style.theme_use("clam")
        except Exception:
            pass

        style.configure("TFrame", background=self.colors["bg"])
        style.configure("Panel.TFrame", background=self.colors["panel"])
        style.configure("Card.TFrame", background=self.colors["card"])

        style.configure("TLabelframe",
                        background=self.colors["panel"],
                        foreground=self.colors["text"])
        style.configure("TLabelframe.Label",
                        background=self.colors["panel"],
                        foreground=self.colors["accent"],
                        font=("Segoe UI", 10, "bold"))

        style.configure("TLabel",
                        background=self.colors["bg"],
                        foreground=self.colors["text"],
                        font=("Segoe UI", 10))

        style.configure("Muted.TLabel",
                        background=self.colors["card"],
                        foreground=self.colors["muted"],
                        font=("Segoe UI", 9))

        style.configure("CardTitle.TLabel",
                        background=self.colors["card"],
                        foreground=self.colors["accent"],
                        font=("Segoe UI", 10, "bold"))

        style.configure("CardValue.TLabel",
                        background=self.colors["card"],
                        foreground=self.colors["text"],
                        font=("Segoe UI", 13, "bold"))

        style.configure("TEntry",
                        fieldbackground="#f8fafc",
                        foreground="#111827",
                        padding=6)

        style.configure("TNotebook",
                        background=self.colors["bg"],
                        borderwidth=0)

        style.configure("TNotebook.Tab",
                        background=self.colors["panel"],
                        foreground=self.colors["text"],
                        padding=(12, 8),
                        font=("Segoe UI", 10, "bold"))
        style.map("TNotebook.Tab",
                  background=[("selected", self.colors["accent"])],
                  foreground=[("selected", "#0f172a")])

        style.configure("Treeview",
                        background="#f8fafc",
                        foreground="#111827",
                        fieldbackground="#f8fafc",
                        rowheight=28,
                        font=("Consolas", 10))
        style.configure("Treeview.Heading",
                        background="#dbeafe",
                        foreground="#0f172a",
                        font=("Segoe UI", 10, "bold"))
        style.map("Treeview",
                  background=[("selected", "#bfdbfe")],
                  foreground=[("selected", "#111827")])

    # =========================
    # UI
    # =========================
    def _build_header(self):
        header = tk.Frame(self.root, bg=self.colors["panel"], bd=0, highlightthickness=0)
        header.grid(row=0, column=0, sticky="ew", padx=12, pady=(12, 8))
        header.columnconfigure(0, weight=1)

        title = tk.Label(
            header,
            text="🌦️ MeteoApp • Consulta Atual + Previsão Horária",
            bg=self.colors["panel"],
            fg=self.colors["text"],
            font=("Segoe UI", 14, "bold")
        )
        title.grid(row=0, column=0, sticky="w", padx=12, pady=(10, 4))

        subtitle = tk.Label(
            header,
            text="Digite latitude/longitude, consulte os dados e visualize tabela + gráficos",
            bg=self.colors["panel"],
            fg=self.colors["muted"],
            font=("Segoe UI", 9)
        )
        subtitle.grid(row=1, column=0, sticky="w", padx=12, pady=(0, 10))

    def _build_body(self):
        body = ttk.Frame(self.root)
        body.grid(row=1, column=0, sticky="nsew", padx=12, pady=(0, 12))
        body.columnconfigure(0, weight=1)
        body.rowconfigure(1, weight=1)

        self._build_input_panel(body)
        self._build_tabs(body)
        self._build_status_bar(body)

    def _build_input_panel(self, parent):
        frame = ttk.LabelFrame(parent, text="Parâmetros da Consulta")
        frame.grid(row=0, column=0, sticky="ew", pady=(0, 10))
        for c in range(12):
            frame.columnconfigure(c, weight=0)
        frame.columnconfigure(11, weight=1)

        ttk.Label(frame, text="Latitude:").grid(row=0, column=0, padx=(10, 4), pady=10, sticky="w")
        self.lat_var = tk.StringVar(value="-22.815313")
        ttk.Entry(frame, textvariable=self.lat_var, width=16).grid(row=0, column=1, padx=4, pady=10)

        ttk.Label(frame, text="Longitude:").grid(row=0, column=2, padx=(10, 4), pady=10, sticky="w")
        self.lon_var = tk.StringVar(value="-47.06914")
        ttk.Entry(frame, textvariable=self.lon_var, width=16).grid(row=0, column=3, padx=4, pady=10)

        ttk.Label(frame, text="Previsões:").grid(row=0, column=4, padx=(10, 4), pady=10, sticky="w")
        self.points_var = tk.StringVar(value="12")
        ttk.Entry(frame, textvariable=self.points_var, width=8).grid(row=0, column=5, padx=4, pady=10)

        ttk.Label(frame, text="Intervalo (h):").grid(row=0, column=6, padx=(10, 4), pady=10, sticky="w")
        self.step_var = tk.StringVar(value="2")
        ttk.Entry(frame, textvariable=self.step_var, width=8).grid(row=0, column=7, padx=4, pady=10)

        # Botões coloridos (tk.Button para personalização visual)
        btn_consultar = tk.Button(
            frame, text="Consultar", command=self.consultar,
            bg=self.colors["green"], fg="white", activebackground="#16a34a",
            activeforeground="white", relief="flat", padx=12, pady=6,
            font=("Segoe UI", 9, "bold"), cursor="hand2"
        )
        btn_consultar.grid(row=0, column=8, padx=(12, 6), pady=8)

        btn_copiar = tk.Button(
            frame, text="Copiar resultados", command=self.copiar_resultados,
            bg=self.colors["accent"], fg="#082f49", activebackground="#0ea5e9",
            activeforeground="white", relief="flat", padx=12, pady=6,
            font=("Segoe UI", 9, "bold"), cursor="hand2"
        )
        btn_copiar.grid(row=0, column=9, padx=6, pady=8)

        btn_exportar = tk.Button(
            frame, text="Exportar CSV", command=self.exportar_csv,
            bg=self.colors["orange"], fg="#3f2a00", activebackground="#d97706",
            activeforeground="white", relief="flat", padx=12, pady=6,
            font=("Segoe UI", 9, "bold"), cursor="hand2"
        )
        btn_exportar.grid(row=0, column=10, padx=6, pady=8)

        btn_limpar = tk.Button(
            frame, text="Limpar", command=self.limpar_resultados,
            bg=self.colors["red"], fg="white", activebackground="#dc2626",
            activeforeground="white", relief="flat", padx=12, pady=6,
            font=("Segoe UI", 9, "bold"), cursor="hand2"
        )
        btn_limpar.grid(row=0, column=11, padx=(6, 12), pady=8, sticky="w")

    def _build_tabs(self, parent):
        self.notebook = ttk.Notebook(parent)
        self.notebook.grid(row=1, column=0, sticky="nsew")
        parent.rowconfigure(1, weight=1)

        self.tab_now = ttk.Frame(self.notebook, style="Panel.TFrame")
        self.tab_table = ttk.Frame(self.notebook, style="Panel.TFrame")
        self.tab_graph = ttk.Frame(self.notebook, style="Panel.TFrame")

        self.notebook.add(self.tab_now, text="AGORA")
        self.notebook.add(self.tab_table, text="PREVISÃO (TABELA)")
        self.notebook.add(self.tab_graph, text="GRÁFICOS")

        self._build_tab_now()
        self._build_tab_table()
        self._build_tab_graph()

    def _build_tab_now(self):
        self.tab_now.configure(style="Panel.TFrame")
        self.tab_now.columnconfigure(0, weight=1)
        self.tab_now.columnconfigure(1, weight=1)
        self.tab_now.rowconfigure(1, weight=1)

        top_info = tk.Frame(self.tab_now, bg=self.colors["panel"])
        top_info.grid(row=0, column=0, columnspan=2, sticky="ew", padx=10, pady=10)
        top_info.columnconfigure(0, weight=1)
        top_info.columnconfigure(1, weight=1)

        self.lbl_now_title = tk.Label(
            top_info, text="Condição atual da localização consultada",
            bg=self.colors["panel"], fg=self.colors["text"], font=("Segoe UI", 11, "bold")
        )
        self.lbl_now_title.grid(row=0, column=0, sticky="w", padx=10, pady=(6, 2))

        self.lbl_now_meta = tk.Label(
            top_info, text="Fuso: - | Hora: -",
            bg=self.colors["panel"], fg=self.colors["muted"], font=("Segoe UI", 9)
        )
        self.lbl_now_meta.grid(row=1, column=0, sticky="w", padx=10, pady=(0, 8))

        cards_container = tk.Frame(self.tab_now, bg=self.colors["panel"])
        cards_container.grid(row=1, column=0, columnspan=2, sticky="nsew", padx=10, pady=(0, 10))
        for i in range(2):
            cards_container.columnconfigure(i, weight=1)
        for i in range(2):
            cards_container.rowconfigure(i, weight=1)

        self.card_temp_value = self._create_card(cards_container, 0, 0, "🌡️ Temperatura", "- °C")
        self.card_hum_value = self._create_card(cards_container, 0, 1, "💧 Humidade Relativa", "- %")
        self.card_pmsl_value = self._create_card(cards_container, 1, 0, "📉 Pressão MSL", "- hPa")
        self.card_psfc_value = self._create_card(cards_container, 1, 1, "📍 Pressão Superfície", "- hPa")

    def _create_card(self, parent, row, col, title, default_value):
        card = tk.Frame(parent, bg=self.colors["card"], bd=0, highlightthickness=1, highlightbackground="#334155")
        card.grid(row=row, column=col, sticky="nsew", padx=8, pady=8)
        card.columnconfigure(0, weight=1)
        card.rowconfigure(1, weight=1)

        title_lbl = tk.Label(
            card, text=title, bg=self.colors["card"], fg=self.colors["accent"],
            font=("Segoe UI", 10, "bold")
        )
        title_lbl.grid(row=0, column=0, sticky="w", padx=12, pady=(12, 4))

        value_lbl = tk.Label(
            card, text=default_value, bg=self.colors["card"], fg=self.colors["text"],
            font=("Segoe UI", 16, "bold")
        )
        value_lbl.grid(row=1, column=0, sticky="w", padx=12, pady=(0, 12))

        return value_lbl

    def _build_tab_table(self):
        self.tab_table.columnconfigure(0, weight=1)
        self.tab_table.rowconfigure(1, weight=1)

        top = tk.Frame(self.tab_table, bg=self.colors["panel"])
        top.grid(row=0, column=0, sticky="ew", padx=10, pady=(10, 6))
        top.columnconfigure(0, weight=1)

        self.lbl_table_info = tk.Label(
            top, text="Previsão ainda não consultada.",
            bg=self.colors["panel"], fg=self.colors["muted"], font=("Segoe UI", 9)
        )
        self.lbl_table_info.grid(row=0, column=0, sticky="w", padx=6, pady=6)

        frame = tk.Frame(self.tab_table, bg=self.colors["panel"])
        frame.grid(row=1, column=0, sticky="nsew", padx=10, pady=(0, 10))
        frame.columnconfigure(0, weight=1)
        frame.rowconfigure(0, weight=1)

        columns = ("time", "temp", "rh", "pmsl", "psfc")
        self.tree = ttk.Treeview(frame, columns=columns, show="headings")

        self.tree.heading("time", text="Data/Hora")
        self.tree.heading("temp", text="Temperatura (°C)")
        self.tree.heading("rh", text="Humidade (%)")
        self.tree.heading("pmsl", text="Pressão MSL (hPa)")
        self.tree.heading("psfc", text="Pressão superfície (hPa)")

        self.tree.column("time", width=220, anchor="center")
        self.tree.column("temp", width=150, anchor="center")
        self.tree.column("rh", width=130, anchor="center")
        self.tree.column("pmsl", width=170, anchor="center")
        self.tree.column("psfc", width=190, anchor="center")

        vsb = ttk.Scrollbar(frame, orient="vertical", command=self.tree.yview)
        hsb = ttk.Scrollbar(frame, orient="horizontal", command=self.tree.xview)
        self.tree.configure(yscrollcommand=vsb.set, xscrollcommand=hsb.set)

        self.tree.grid(row=0, column=0, sticky="nsew")
        vsb.grid(row=0, column=1, sticky="ns")
        hsb.grid(row=1, column=0, sticky="ew")

    def _build_tab_graph(self):
        self.tab_graph.columnconfigure(0, weight=1)
        self.tab_graph.rowconfigure(1, weight=1)

        top = tk.Frame(self.tab_graph, bg=self.colors["panel"])
        top.grid(row=0, column=0, sticky="ew", padx=10, pady=(10, 6))
        top.columnconfigure(4, weight=1)

        tk.Label(
            top, text="Tipo de gráfico:",
            bg=self.colors["panel"], fg=self.colors["text"], font=("Segoe UI", 10, "bold")
        ).grid(row=0, column=0, padx=(6, 6), pady=6, sticky="w")

        self.graph_mode_var = tk.StringVar(value="Tudo")
        self.graph_mode_combo = ttk.Combobox(
            top,
            textvariable=self.graph_mode_var,
            values=["Tudo", "Temperatura", "Humidade", "Pressões"],
            state="readonly",
            width=18
        )
        self.graph_mode_combo.grid(row=0, column=1, padx=6, pady=6, sticky="w")
        self.graph_mode_combo.bind("<<ComboboxSelected>>", lambda e: self.update_graph())

        btn_refresh_graph = tk.Button(
            top, text="Atualizar gráfico", command=self.update_graph,
            bg=self.colors["purple"], fg="white", activebackground="#9333ea",
            activeforeground="white", relief="flat", padx=12, pady=5,
            font=("Segoe UI", 9, "bold"), cursor="hand2"
        )
        btn_refresh_graph.grid(row=0, column=2, padx=6, pady=6)

        self.lbl_graph_info = tk.Label(
            top, text="Sem dados para plotar.",
            bg=self.colors["panel"], fg=self.colors["muted"], font=("Segoe UI", 9)
        )
        self.lbl_graph_info.grid(row=0, column=4, padx=6, pady=6, sticky="w")

        # Figura Matplotlib
        graph_container = tk.Frame(self.tab_graph, bg=self.colors["panel"])
        graph_container.grid(row=1, column=0, sticky="nsew", padx=10, pady=(0, 10))
        graph_container.columnconfigure(0, weight=1)
        graph_container.rowconfigure(0, weight=1)

        self.figure = Figure(figsize=(8, 4.8), dpi=100)
        self.ax = self.figure.add_subplot(111)

        self.figure.patch.set_facecolor("#ffffff")

        self.canvas = FigureCanvasTkAgg(self.figure, master=graph_container)
        self.canvas.get_tk_widget().grid(row=0, column=0, sticky="nsew")

        toolbar_frame = tk.Frame(graph_container, bg=self.colors["panel"])
        toolbar_frame.grid(row=1, column=0, sticky="ew")
        self.toolbar = NavigationToolbar2Tk(self.canvas, toolbar_frame)
        self.toolbar.update()

        self._draw_placeholder_graph()

    def _build_status_bar(self, parent):
        self.status_var = tk.StringVar(value="Pronto. Preencha latitude/longitude e clique em Consultar.")
        status = tk.Label(
            parent,
            textvariable=self.status_var,
            bg=self.colors["panel2"],
            fg=self.colors["muted"],
            anchor="w",
            padx=10,
            pady=6,
            font=("Segoe UI", 9)
        )
        status.grid(row=2, column=0, sticky="ew")

    # =========================
    # AÇÕES
    # =========================
    def consultar(self):
        try:
            lat = float(self.lat_var.get().strip().replace(",", "."))
            lon = float(self.lon_var.get().strip().replace(",", "."))
            forecast_points = int(self.points_var.get().strip())
            step_hours = int(self.step_var.get().strip())

            if forecast_points <= 0 or step_hours <= 0:
                raise ValueError
        except ValueError:
            messagebox.showerror(
                "Entrada inválida",
                "Verifique os campos:\n"
                "• Latitude e Longitude devem ser números\n"
                "• Previsões e Intervalo devem ser inteiros positivos"
            )
            return

        self.status_var.set("Consultando a API Open-Meteo...")
        self.root.update_idletasks()

        try:
            result = get_now_and_next_hours(
                lat=lat,
                lon=lon,
                forecast_points=forecast_points,
                step_hours=step_hours
            )
        except requests.exceptions.RequestException as e:
            messagebox.showerror("Erro de rede/API", f"Falha na consulta:\n{e}")
            self.status_var.set("Erro na consulta.")
            return
        except Exception as e:
            messagebox.showerror("Erro", f"Ocorreu um erro:\n{e}")
            self.status_var.set("Erro inesperado.")
            return

        self.result_data = {
            "query_lat": lat,
            "query_lon": lon,
            "forecast_points": forecast_points,
            "step_hours": step_hours,
            "result": result
        }

        self._update_now_tab()
        self._update_table_tab()
        self.update_graph()

        forecast_count = len(result.get("forecast", []))
        self.status_var.set(
            f"Consulta concluída ✅ | lat={lat} lon={lon} | {forecast_count} previsões ({forecast_count * step_hours}h)"
        )

    def limpar_resultados(self):
        self.result_data = None

        self.lbl_now_meta.config(text="Fuso: - | Hora: -")
        self.card_temp_value.config(text="- °C")
        self.card_hum_value.config(text="- %")
        self.card_pmsl_value.config(text="- hPa")
        self.card_psfc_value.config(text="- hPa")

        self.lbl_table_info.config(text="Previsão ainda não consultada.")
        for item in self.tree.get_children():
            self.tree.delete(item)

        self.lbl_graph_info.config(text="Sem dados para plotar.")
        self._draw_placeholder_graph()

        self.status_var.set("Resultados limpos.")

    def copiar_resultados(self):
        if not self.result_data:
            messagebox.showinfo("Copiar resultados", "Ainda não há resultados para copiar.")
            return

        text = self._build_report_text()
        self.root.clipboard_clear()
        self.root.clipboard_append(text)
        self.root.update()  # garante persistência do clipboard
        self.status_var.set("Resultados copiados para a área de transferência ✅")
        messagebox.showinfo("Copiar resultados", "Resultados copiados para a área de transferência.")

    def exportar_csv(self):
        if not self.result_data:
            messagebox.showinfo("Exportar CSV", "Ainda não há resultados para exportar.")
            return

        save_path = filedialog.asksaveasfilename(
            title="Guardar previsão em CSV",
            defaultextension=".csv",
            filetypes=[("CSV", "*.csv"), ("Todos os ficheiros", "*.*")]
        )
        if not save_path:
            return

        payload = self.result_data["result"]
        cur = payload.get("current", {}) or {}
        forecast = payload.get("forecast", []) or []

        try:
            with open(save_path, "w", newline="", encoding="utf-8-sig") as f:
                writer = csv.writer(f, delimiter=";")

                # Bloco metadata
                writer.writerow(["consulta_lat", self.result_data["query_lat"]])
                writer.writerow(["consulta_lon", self.result_data["query_lon"]])
                writer.writerow(["timezone", payload.get("timezone")])
                writer.writerow(["current_time", cur.get("time")])
                writer.writerow(["current_temperature_2m", cur.get("temperature_2m")])
                writer.writerow(["current_relative_humidity_2m", cur.get("relative_humidity_2m")])
                writer.writerow(["current_pressure_msl", cur.get("pressure_msl")])
                writer.writerow(["current_surface_pressure", cur.get("surface_pressure")])
                writer.writerow([])

                # Cabeçalho da tabela
                writer.writerow([
                    "forecast_time",
                    "temperature_2m_c",
                    "relative_humidity_2m_pct",
                    "pressure_msl_hpa",
                    "surface_pressure_hpa"
                ])

                for row in forecast:
                    writer.writerow([
                        row.get("time"),
                        row.get("temperature_2m"),
                        row.get("relative_humidity_2m"),
                        row.get("pressure_msl"),
                        row.get("surface_pressure"),
                    ])

            self.status_var.set(f"CSV exportado com sucesso ✅ | {save_path}")
            messagebox.showinfo("Exportar CSV", "CSV exportado com sucesso.")
        except Exception as e:
            messagebox.showerror("Exportar CSV", f"Falha ao exportar CSV:\n{e}")
            self.status_var.set("Erro ao exportar CSV.")

    # =========================
    # UPDATE UI
    # =========================
    def _update_now_tab(self):
        if not self.result_data:
            return

        payload = self.result_data["result"]
        cur = payload.get("current", {}) or {}
        tz = payload.get("timezone", "-")

        self.lbl_now_meta.config(text=f"Fuso: {tz} | Hora: {cur.get('time', '-')}")
        self.card_temp_value.config(text=f"{cur.get('temperature_2m', '-')} °C")
        self.card_hum_value.config(text=f"{cur.get('relative_humidity_2m', '-')} %")
        self.card_pmsl_value.config(text=f"{cur.get('pressure_msl', '-')} hPa")
        self.card_psfc_value.config(text=f"{cur.get('surface_pressure', '-')} hPa")

    def _update_table_tab(self):
        if not self.result_data:
            return

        payload = self.result_data["result"]
        forecast = payload.get("forecast", [])
        step_hours = self.result_data["step_hours"]
        lat = self.result_data["query_lat"]
        lon = self.result_data["query_lon"]

        self.lbl_table_info.config(
            text=f"Local: lat={lat} | lon={lon} • {len(forecast)} previsões • intervalo {step_hours}h"
        )

        for item in self.tree.get_children():
            self.tree.delete(item)

        for row in forecast:
            self.tree.insert(
                "",
                "end",
                values=(
                    row.get("time", "-"),
                    row.get("temperature_2m", "-"),
                    row.get("relative_humidity_2m", "-"),
                    row.get("pressure_msl", "-"),
                    row.get("surface_pressure", "-"),
                )
            )

    # =========================
    # GRÁFICOS
    # =========================
    def _draw_placeholder_graph(self):
        self.ax.clear()
        self.ax.text(0.5, 0.5, "Sem dados para plotar.\nFaça uma consulta primeiro.",
                     ha="center", va="center", fontsize=12, color="#64748b")
        self.ax.set_axis_off()
        self.canvas.draw_idle()

    def update_graph(self):
        if not self.result_data:
            self._draw_placeholder_graph()
            return

        payload = self.result_data["result"]
        forecast = payload.get("forecast", [])
        if not forecast:
            self._draw_placeholder_graph()
            return

        mode = self.graph_mode_var.get()
        x_labels = [row.get("time", "")[-5:] for row in forecast]  # HH:MM
        temps = [row.get("temperature_2m") for row in forecast]
        rhs = [row.get("relative_humidity_2m") for row in forecast]
        pmsl = [row.get("pressure_msl") for row in forecast]
        psfc = [row.get("surface_pressure") for row in forecast]

        self.figure.clf()

        if mode == "Tudo":
            ax1 = self.figure.add_subplot(111)
            ax2 = ax1.twinx()

            ax1.plot(x_labels, temps, marker="o", linewidth=2, label="Temp (°C)")
            ax1.plot(x_labels, rhs, marker="s", linewidth=2, label="Hum (%)")
            ax2.plot(x_labels, pmsl, marker="^", linewidth=2, linestyle="--", label="P MSL (hPa)")
            ax2.plot(x_labels, psfc, marker="d", linewidth=2, linestyle="--", label="P Sup (hPa)")

            ax1.set_title("Previsão • Temperatura / Humidade / Pressões", fontsize=12, fontweight="bold")
            ax1.set_xlabel("Hora")
            ax1.set_ylabel("Temp / Hum")
            ax2.set_ylabel("Pressão (hPa)")
            ax1.grid(True, linestyle=":", alpha=0.5)

            # Junta legendas dos dois eixos
            h1, l1 = ax1.get_legend_handles_labels()
            h2, l2 = ax2.get_legend_handles_labels()
            ax1.legend(h1 + h2, l1 + l2, loc="best", fontsize=9)

            for lbl in ax1.get_xticklabels():
                lbl.set_rotation(45)

        elif mode == "Temperatura":
            ax = self.figure.add_subplot(111)
            ax.plot(x_labels, temps, marker="o", linewidth=2)
            ax.set_title("Previsão • Temperatura (°C)", fontsize=12, fontweight="bold")
            ax.set_xlabel("Hora")
            ax.set_ylabel("Temperatura (°C)")
            ax.grid(True, linestyle=":", alpha=0.5)
            for lbl in ax.get_xticklabels():
                lbl.set_rotation(45)

        elif mode == "Humidade":
            ax = self.figure.add_subplot(111)
            ax.plot(x_labels, rhs, marker="s", linewidth=2)
            ax.set_title("Previsão • Humidade Relativa (%)", fontsize=12, fontweight="bold")
            ax.set_xlabel("Hora")
            ax.set_ylabel("Humidade (%)")
            ax.grid(True, linestyle=":", alpha=0.5)
            for lbl in ax.get_xticklabels():
                lbl.set_rotation(45)

        else:  # Pressões
            ax = self.figure.add_subplot(111)
            ax.plot(x_labels, pmsl, marker="^", linewidth=2, linestyle="--", label="MSL")
            ax.plot(x_labels, psfc, marker="d", linewidth=2, linestyle="--", label="Superfície")
            ax.set_title("Previsão • Pressões (hPa)", fontsize=12, fontweight="bold")
            ax.set_xlabel("Hora")
            ax.set_ylabel("Pressão (hPa)")
            ax.grid(True, linestyle=":", alpha=0.5)
            ax.legend(loc="best")
            for lbl in ax.get_xticklabels():
                lbl.set_rotation(45)

        self.figure.tight_layout()
        self.canvas.draw_idle()

        self.lbl_graph_info.config(
            text=f"Gráfico atualizado • modo: {mode} • {len(forecast)} pontos"
        )

    # =========================
    # UTIL
    # =========================
    def _build_report_text(self) -> str:
        if not self.result_data:
            return ""

        payload = self.result_data["result"]
        cur = payload.get("current", {}) or {}
        forecast = payload.get("forecast", []) or []

        lat = self.result_data["query_lat"]
        lon = self.result_data["query_lon"]
        step_hours = self.result_data["step_hours"]
        tz = payload.get("timezone")

        lines = []
        lines.append("RELATÓRIO METEOROLÓGICO (Open-Meteo)")
        lines.append("=" * 45)
        lines.append(f"Latitude: {lat}")
        lines.append(f"Longitude: {lon}")
        lines.append(f"Timezone: {tz}")
        lines.append("")
        lines.append("AGORA")
        lines.append(f"  Hora: {cur.get('time')}")
        lines.append(f"  Temperatura: {cur.get('temperature_2m')} °C")
        lines.append(f"  Humidade relativa: {cur.get('relative_humidity_2m')} %")
        lines.append(f"  Pressão MSL: {cur.get('pressure_msl')} hPa")
        lines.append(f"  Pressão superfície: {cur.get('surface_pressure')} hPa")
        lines.append("")
        lines.append(f"PREVISÃO ({len(forecast)} pontos, intervalo de {step_hours}h)")
        for row in forecast:
            lines.append(
                f"  {row.get('time')} | "
                f"T={row.get('temperature_2m')}°C | "
                f"RH={row.get('relative_humidity_2m')}% | "
                f"Pmsl={row.get('pressure_msl')}hPa | "
                f"Psfc={row.get('surface_pressure')}hPa"
            )

        return "\n".join(lines)


if __name__ == "__main__":
    root = tk.Tk()
    app = MeteoApp(root)
    root.mainloop()