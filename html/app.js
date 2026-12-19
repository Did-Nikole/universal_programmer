(() => {
  "use strict";

  const FALLBACK_DEVICES = [
    { id: "stm32g431", label: "STM32G431CB (SWD)", protocol: "swd", hv_capable: false, idcode: "0x2BA01477", base_address: "0x08000000", page_size: 2048, vref_min_mv: 3000, vref_max_mv: 3600, clock_hz: 4000000, serial_addr: "0x0801F800" },
    { id: "stm32f407", label: "STM32F407VG (SWD)", protocol: "swd", hv_capable: false, idcode: "0x2BA01477", base_address: "0x08000000", page_size: 2048, vref_min_mv: 3000, vref_max_mv: 3600, clock_hz: 4000000, serial_addr: "0x080FF000" },
    { id: "stm32f429", label: "STM32F429VG (JTAG)", protocol: "jtag", hv_capable: false, idcode: "0x4BA00477", base_address: "0x08000000", page_size: 2048, vref_min_mv: 3000, vref_max_mv: 3600, clock_hz: 2000000, serial_addr: "0x080FF000" },
    { id: "attiny1616", label: "ATtiny1616 (UPDI + 12V HV)", protocol: "updi_hv12", hv_capable: true, idcode: "0x001E9421", base_address: "0x00000000", page_size: 64, vref_min_mv: 1800, vref_max_mv: 5500, clock_hz: 115200, serial_addr: "0x00001300" },
    { id: "atmega328p", label: "ATmega328P (AVR ISP)", protocol: "avr_isp", hv_capable: false, idcode: "0x001E950F", base_address: "0x00000000", page_size: 128, vref_min_mv: 2700, vref_max_mv: 5500, clock_hz: 250000, serial_addr: "0x00000000" },
    { id: "w25q64jv", label: "W25Q64JV (SPI NOR Flash)", protocol: "spi_flash", hv_capable: false, idcode: "0x00EF4017", base_address: "0x00000000", page_size: 256, vref_min_mv: 2700, vref_max_mv: 3600, clock_hz: 8000000, serial_addr: "0x007FF000" },
    { id: "at24c256", label: "AT24C256 (I²C EEPROM + Pull-ups)", protocol: "i2c_eeprom", hv_capable: false, i2c_pullups: true, i2c_addr: "0x50", idcode: "0x00000050", base_address: "0x00000000", page_size: 64, vref_min_mv: 1800, vref_max_mv: 5500, clock_hz: 100000, serial_addr: "0x00007F00" },
    { id: "cortex_m_1v2", label: "1.2V Low-Voltage ARM (SWD)", protocol: "swd", hv_capable: false, idcode: "0x2BA01477", base_address: "0x00000000", page_size: 1024, vref_min_mv: 1100, vref_max_mv: 1350, clock_hz: 1000000, serial_addr: "0x0000F000" }
  ];

  const state = {
    devices: [...FALLBACK_DEVICES],
    live: false,
    busy: false,
    mscActive: false,
    fileName: null,
    fileBytes: null,
    fileCrc32: 0,
    logEntries: [],
    sdFiles: [
      { name: "devices.json", size: 2200, modified: "2026-12-18 13:20", data: new TextEncoder().encode(JSON.stringify({ schema_version: 1, devices: FALLBACK_DEVICES }, null, 2)) },
      { name: "motor_ctrl_v2.upkg", size: 49152, modified: "2026-12-18 11:10", data: new Uint8Array([0x55, 0x50, 0x4B, 0x47]) },
      { name: "motor_ctrl_v2.batch.json", size: 175, modified: "2026-12-18 11:10", data: new TextEncoder().encode(JSON.stringify({ package: "motor_ctrl_v2.upkg", batch_name: "PROD-2026-W51", prefix: "MC2-", start_id: 1, end_id: 50, next_id: 1, width: 6, serial_addr: "0x0801F800" }, null, 2)) }
    ]
  };

  const $ = (id) => document.getElementById(id);

  // IEEE 802.3 CRC32 (matches pc/src/crc32.cpp & stm32f405/src/upkg_stream.c)
  const crcTable = (() => {
    const t = new Uint32Array(256);
    for (let i = 0; i < 256; i++) {
      let c = i;
      for (let b = 0; b < 8; b++) c = (c & 1) ? (0xEDB88320 ^ (c >>> 1)) : (c >>> 1);
      t[i] = c >>> 0;
    }
    return t;
  })();

  function crc32(bytes) {
    let c = 0xFFFFFFFF;
    for (let i = 0; i < bytes.length; i++) c = crcTable[(c ^ bytes[i]) & 0xFF] ^ (c >>> 8);
    return (~c) >>> 0;
  }

  function hex32(v) { return "0x" + (v >>> 0).toString(16).toUpperCase().padStart(8, "0"); }

  function formatBytes(n) {
    if (n < 1024) return `${n} B`;
    if (n < 1024 * 1024) return `${(n / 1024).toFixed(1)} KB`;
    return `${(n / (1024 * 1024)).toFixed(2)} MB`;
  }

  function setLed(color) { $("ws2812-led").className = "led led-" + color; }

  function log(msg) {
    const now = new Date().toTimeString().slice(0, 8);
    const el = $("console-log");
    el.textContent += `[${now}] ${msg}\n`;
    el.scrollTop = el.scrollHeight;
  }

  function setProgress(pct, text) {
    $("progress-fill").style.width = `${pct}%`;
    $("progress-text").textContent = text;
  }

  // Append to unified /programming.log: "<unix_ts> [success|error|info] <message> <details>"
  function appendAuditLog(level, message, details = "") {
    const ts = Math.floor(Date.now() / 1000);
    const line = `${ts} [${level}] ${message}${details ? " " + details : ""}`;
    state.logEntries.push({ ts, level, line });
    renderAuditLog();
    syncAuditLogToSd();
  }

  function buildAuditLogText() {
    return state.logEntries.map((e) => e.line).join("\n") + (state.logEntries.length ? "\n" : "");
  }

  function syncAuditLogToSd() {
    const bytes = new TextEncoder().encode(buildAuditLogText());
    const nowStr = new Date().toISOString().slice(0, 16).replace("T", " ");
    const existing = state.sdFiles.find((f) => f.name === "programming.log");
    if (existing) {
      existing.size = bytes.length;
      existing.modified = nowStr;
      existing.data = bytes;
    } else {
      state.sdFiles.push({ name: "programming.log", size: bytes.length, modified: nowStr, data: bytes });
    }
    renderSdFiles();
  }

  function renderAuditLog() {
    const filter = $("rep-filter").value;
    const query = $("rep-search").value.trim().toLowerCase();

    let succ = 0, err = 0, info = 0;
    for (const e of state.logEntries) {
      if (e.level === "success") succ++;
      else if (e.level === "error") err++;
      else info++;
    }

    $("tel-yield").textContent = `P:${succ} / F:${err}`;
    $("tab-rep-count").textContent = String(state.logEntries.length);
    $("st-total").textContent = String(state.logEntries.length);
    $("st-pass").textContent = String(succ);
    $("st-fail").textContent = String(err);
    $("st-info").textContent = String(info);

    const endId = Number($("batch-end").value) || 0;
    const nextId = Number($("ser-next").value) || 0;
    const rem = $("ser-en").checked ? Math.max(0, endId - nextId + 1) : 0;
    $("st-rem").textContent = $("ser-en").checked ? String(rem) : "—";

    const lines = state.logEntries.filter((e) => {
      if (filter !== "ALL" && e.level !== filter) return false;
      if (query && !e.line.toLowerCase().includes(query)) return false;
      return true;
    }).map((e) => e.line);

    const view = $("audit-log-view");
    view.textContent = lines.length ? lines.join("\n") : "(no matching entries in /programming.log)";
    view.scrollTop = view.scrollHeight;
  }

  // Tab switching
  function switchTab(tabId) {
    document.querySelectorAll(".tab").forEach((b) => {
      const active = b.dataset.tab === tabId;
      b.classList.toggle("active", active);
      b.setAttribute("aria-selected", String(active));
    });
    document.querySelectorAll(".tab-panel").forEach((p) => {
      p.classList.toggle("active", p.id === `tab-${tabId}`);
    });
  }
  document.querySelectorAll(".tab").forEach((b) => b.addEventListener("click", () => switchTab(b.dataset.tab)));

  // Gate 12V HV options unless a 12V-compatible UPDI IC/protocol is selected
  function updateHvGating() {
    const dev = state.devices[Number($("preset-select").value)] || state.devices[0];
    const proto = $("protocol-select").value;
    const isUpdiProto = (proto === "updi" || proto === "updi_hv12");
    const allowHv = Boolean((dev && dev.hv_capable) || isUpdiProto);

    const hvBtn = $("btn-hv-unlock");
    const hvChk = $("opt-hv");
    const hvLbl = hvChk.closest("label");

    hvBtn.disabled = !allowHv;
    hvChk.disabled = !allowHv;
    if (hvLbl) hvLbl.classList.toggle("disabled", !allowHv);
    if (!allowHv) {
      hvChk.checked = false;
      hvBtn.title = "Disabled: select a 12V-compatible UPDI IC/protocol first";
    } else {
      hvBtn.title = "Pulse 12.0V onto UPDI pin to unlock UPDI/RST";
    }
  }

  // Cat-proof "Are you sure?" modal (focuses Cancel by default)
  function askConfirm({ title, body, hvWarning = false, okLabel = "Yes, Proceed" }) {
    return new Promise((resolve) => {
      const modal = $("confirm-modal");
      $("confirm-title").textContent = title;
      $("confirm-body").textContent = body;
      $("confirm-hv-warn").classList.toggle("hidden", !hvWarning);
      $("confirm-ok").textContent = okLabel;
      modal.classList.remove("hidden");
      $("confirm-cancel").focus();

      const cleanup = (result) => {
        modal.classList.add("hidden");
        $("confirm-ok").onclick = null;
        $("confirm-cancel").onclick = null;
        document.removeEventListener("keydown", onKey);
        resolve(result);
      };
      const onKey = (e) => { if (e.key === "Escape") cleanup(false); };
      $("confirm-ok").onclick = () => cleanup(true);
      $("confirm-cancel").onclick = () => cleanup(false);
      document.addEventListener("keydown", onKey);
    });
  }

  function applyDevice(d) {
    if (!d) return;
    $("protocol-select").value = d.protocol || "swd";
    $("target-family").value = d.id || "";
    $("base-addr").value = d.base_address || "0x08000000";
    $("expected-id").value = d.idcode || "";
    $("clock-hz").value = d.clock_hz || 4000000;
    $("vref-min").value = d.vref_min_mv || 1800;
    $("vref-max").value = d.vref_max_mv || 5500;
    $("opt-hv").checked = Boolean(d.hv_capable && d.protocol === "updi_hv12");
    $("opt-i2c-pu").checked = Boolean(d.i2c_pullups);
    $("i2c-addr").value = d.i2c_addr || "0x50";
    $("page-size").value = d.page_size || 256;
    if (d.serial_addr) $("ser-addr").value = d.serial_addr;
    updateHvGating();
    log(`Selected IC profile: ${d.label}`);
  }

  function populateDeviceDropdown() {
    const sel = $("preset-select");
    sel.innerHTML = "";
    state.devices.forEach((d, idx) => {
      const opt = document.createElement("option");
      opt.value = String(idx);
      opt.textContent = d.label;
      sel.appendChild(opt);
    });
  }

  function currentBatchConfig() {
    const stem = state.fileName ? state.fileName.replace(/\.[^.]+$/, "") : ($("target-family").value.trim() || "firmware");
    return {
      package: `${stem}.upkg`,
      batch_name: $("batch-name").value.trim() || "BATCH-1",
      prefix: $("ser-prefix").value,
      start_id: Number($("batch-start").value) || 1,
      end_id: Number($("batch-end").value) || 50,
      next_id: Number($("ser-next").value) || 1,
      width: Number($("ser-width").value) || 6,
      format: $("ser-format").value,
      serial_addr: $("ser-addr").value.trim()
    };
  }

  function currentManifest() {
    const stem = state.fileName ? state.fileName.replace(/\.[^.]+$/, "") : "firmware";
    const proto = $("protocol-select").value === "updi_hv12" ? "updi" : $("protocol-select").value;
    let extra = {};
    const rawCustom = $("custom-attrs").value.trim();
    if (rawCustom) {
      try { extra = JSON.parse(rawCustom); }
      catch { log("WARN: Custom attributes JSON is invalid; ignoring."); }
    }
    return {
      format_version: 1,
      name: stem,
      protocol: proto,
      target_family: $("target-family").value.trim(),
      expected_idcode: $("expected-id").value.trim(),
      clock_hz: Number($("clock-hz").value) || 4000000,
      vref_min_mv: Number($("vref-min").value) || 1100,
      vref_max_mv: Number($("vref-max").value) || 5500,
      dut_power_mv: Number($("dut-power-mv").value) || 0,
      hv_updi_unlock: $("opt-hv").checked || $("protocol-select").value === "updi_hv12",
      i2c_pullups: $("opt-i2c-pu").checked,
      i2c_addr: $("i2c-addr").value.trim(),
      page_size: Number($("page-size").value) || 256,
      mass_erase: $("opt-erase").checked,
      verify: $("opt-verify").checked,
      readout_protect: $("opt-rdp").checked,
      reset_after: $("opt-reset").checked,
      serial: {
        enabled: $("ser-en").checked,
        address: $("ser-addr").value.trim(),
        format: $("ser-format").value,
        prefix: $("ser-prefix").value,
        start: Number($("batch-start").value) || 1,
        ...($("batch-end").value ? { end: Number($("batch-end").value) } : {}),
        width: Number($("ser-width").value) || 6
      },
      custom: extra,
      payload: {
        file: "firmware.bin",
        base_address: $("base-addr").value.trim(),
        size: state.fileBytes ? state.fileBytes.length : 0,
        crc32: hex32(state.fileCrc32)
      }
    };
  }

  // POSIX ustar TAR writer & reader (so dropping a .upkg auto-configures the Web UI!)
  function buildUstarTar(files) {
    const enc = new TextEncoder();
    const blocks = [];
    for (const f of files) {
      const hdr = new Uint8Array(512);
      hdr.set(enc.encode(f.name.slice(0, 99)), 0);
      hdr.set(enc.encode("0000644\0"), 100);
      hdr.set(enc.encode("0000000\0"), 108);
      hdr.set(enc.encode("0000000\0"), 116);
      hdr.set(enc.encode(f.data.length.toString(8).padStart(11, "0") + "\0"), 124);
      hdr.set(enc.encode(Math.floor(Date.now() / 1000).toString(8).padStart(11, "0") + "\0"), 136);
      hdr.fill(0x20, 148, 156);
      hdr[156] = 0x30;
      hdr.set(enc.encode("ustar\0"), 257);
      hdr.set(enc.encode("00"), 263);
      let sum = 0;
      for (let i = 0; i < 512; i++) sum += hdr[i];
      hdr.set(enc.encode(sum.toString(8).padStart(6, "0") + "\0 "), 148);
      blocks.push(hdr);
      const padLen = Math.ceil(f.data.length / 512) * 512;
      const body = new Uint8Array(padLen);
      body.set(f.data, 0);
      blocks.push(body);
    }
    blocks.push(new Uint8Array(1024));
    const total = blocks.reduce((a, b) => a + b.length, 0);
    const out = new Uint8Array(total);
    let off = 0;
    for (const b of blocks) { out.set(b, off); off += b.length; }
    return out;
  }

  function parseUstarTar(buf) {
    const dec = new TextDecoder();
    const entries = {};
    let off = 0;
    while (off + 512 <= buf.length) {
      const hdr = buf.subarray(off, off + 512);
      if (hdr.every((b) => b === 0)) break;
      const magic = dec.decode(hdr.subarray(257, 262));
      if (magic !== "ustar") return null;
      const name = dec.decode(hdr.subarray(0, 100)).replace(/\0.*$/, "");
      const sizeStr = dec.decode(hdr.subarray(124, 136)).replace(/\0.*$/, "").trim();
      const size = parseInt(sizeStr, 8) || 0;
      off += 512;
      entries[name] = buf.slice(off, off + size);
      off += Math.ceil(size / 512) * 512;
    }
    return entries;
  }

  function applyManifestToUi(m) {
    if (!m) return;
    if (m.protocol) {
      $("protocol-select").value = (m.protocol === "updi" && m.hv_updi_unlock) ? "updi_hv12" : m.protocol;
    }
    if (m.target_family) {
      $("target-family").value = m.target_family;
      const idx = state.devices.findIndex((d) => d.id.toLowerCase() === m.target_family.toLowerCase());
      if (idx >= 0) $("preset-select").value = String(idx);
    }
    if (m.expected_idcode) $("expected-id").value = m.expected_idcode;
    if (m.clock_hz) $("clock-hz").value = m.clock_hz;
    if (m.vref_min_mv) $("vref-min").value = m.vref_min_mv;
    if (m.vref_max_mv) $("vref-max").value = m.vref_max_mv;
    if (typeof m.dut_power_mv === "number") $("dut-power-mv").value = String(m.dut_power_mv);
    if (m.i2c_addr) $("i2c-addr").value = m.i2c_addr;
    if (m.page_size) $("page-size").value = m.page_size;
    if (typeof m.hv_updi_unlock === "boolean") $("opt-hv").checked = m.hv_updi_unlock;
    if (typeof m.i2c_pullups === "boolean") $("opt-i2c-pu").checked = m.i2c_pullups;
    if (typeof m.mass_erase === "boolean") $("opt-erase").checked = m.mass_erase;
    if (typeof m.verify === "boolean") $("opt-verify").checked = m.verify;
    if (typeof m.readout_protect === "boolean") $("opt-rdp").checked = m.readout_protect;
    if (typeof m.reset_after === "boolean") $("opt-reset").checked = m.reset_after;
    if (m.payload && m.payload.base_address) $("base-addr").value = m.payload.base_address;
    if (m.serial) {
      $("ser-en").checked = Boolean(m.serial.enabled);
      if (m.serial.prefix !== undefined) $("ser-prefix").value = m.serial.prefix;
      if (m.serial.start) { $("batch-start").value = m.serial.start; $("ser-next").value = m.serial.start; }
      if (m.serial.end !== undefined && m.serial.end !== null) $("batch-end").value = m.serial.end;
      if (m.serial.width) $("ser-width").value = m.serial.width;
      if (m.serial.address) $("ser-addr").value = m.serial.address;
    }
    updateHvGating();
  }

  function setLoadedFile(name, bytes) {
    state.fileName = name;
    let payloadBytes = bytes;
    if (name.endsWith(".upkg")) {
      const entries = parseUstarTar(bytes);
      if (entries && entries["manifest.json"]) {
        try {
          const m = JSON.parse(new TextDecoder().decode(entries["manifest.json"]));
          applyManifestToUi(m);
          const fwFile = (m.payload && m.payload.file) || "firmware.bin";
          if (entries[fwFile]) payloadBytes = entries[fwFile];
          log(`Auto-configured UI from ${name} -> manifest.json (${m.target_family}, ${m.protocol})`);
          appendAuditLog("info", "LOAD_UPKG", `pkg=${name} target=${m.target_family} proto=${m.protocol}`);
        } catch {
          log(`WARN: Could not parse manifest.json inside ${name}`);
        }
      }
    }
    state.fileBytes = payloadBytes;
    state.fileCrc32 = crc32(payloadBytes);
    $("file-name").textContent = name;
    $("file-size").textContent = `(${formatBytes(payloadBytes.length)})`;
    $("file-crc").textContent = hex32(state.fileCrc32);
    $("file-info").classList.remove("hidden");
    log(`Ready: ${name} (${payloadBytes.length} bytes, CRC32=${hex32(state.fileCrc32)})`);
  }

  function handleFile(file) {
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => setLoadedFile(file.name, new Uint8Array(reader.result));
    reader.readAsArrayBuffer(file);
  }

  // SD Card Manager (Root /)
  function fileTypeBadge(name) {
    if (name.endsWith(".upkg")) return '<span class="badge badge-upkg">UPKG</span>';
    if (name.endsWith(".batch.json")) return '<span class="badge badge-sim">BATCH</span>';
    if (name === "programming.log" || name.endsWith(".log")) return '<span class="badge badge-csv">LOG</span>';
    return '<span class="badge badge-txt">JSON/FILE</span>';
  }

  function renderSdFiles() {
    const body = $("sd-body");
    body.innerHTML = "";
    $("tab-sd-count").textContent = String(state.sdFiles.length);

    state.sdFiles.forEach((f, idx) => {
      const tr = document.createElement("tr");
      tr.innerHTML = `
        <td><strong>${f.name}</strong></td>
        <td>${fileTypeBadge(f.name)}</td>
        <td>${formatBytes(f.size)}</td>
        <td>${f.modified}</td>
        <td>
          <div class="header-actions">
            ${f.name.endsWith(".upkg") ? `<button class="btn btn-primary btn-sm" data-sd-act="select" data-idx="${idx}">Use</button>` : ""}
            <button class="btn btn-ghost btn-sm" data-sd-act="rename" data-idx="${idx}">Rename</button>
            <button class="btn btn-ghost btn-sm" data-sd-act="download" data-idx="${idx}">Download</button>
            <button class="btn btn-danger btn-sm" data-sd-act="delete" data-idx="${idx}">Delete</button>
          </div>
        </td>
      `;
      body.appendChild(tr);
    });
  }

  $("sd-body").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-sd-act]");
    if (!btn) return;
    const idx = Number(btn.dataset.idx);
    const f = state.sdFiles[idx];
    if (!f) return;

    const act = btn.dataset.sdAct;
    if (act === "select") {
      setLoadedFile(f.name, f.data);
      switchTab("program");
    } else if (act === "rename") {
      const next = prompt("New filename (root /):", f.name);
      if (next && next.trim() && !next.includes("/")) {
        appendAuditLog("info", "SD_RENAME", `from=${f.name} to=${next.trim()}`);
        f.name = next.trim();
        renderSdFiles();
      }
    } else if (act === "download") {
      const a = document.createElement("a");
      a.href = URL.createObjectURL(new Blob([f.data]));
      a.download = f.name;
      a.click();
    } else if (act === "delete") {
      if (confirm(`Delete /${f.name} from microSD?`)) {
        appendAuditLog("info", "SD_DELETE", `file=${f.name}`);
        state.sdFiles.splice(idx, 1);
        renderSdFiles();
      }
    }
  });

  async function runAction(action) {
    if (state.busy || state.mscActive) {
      if (state.mscActive) log("ERROR: Exit USB MSC mode before running target actions.");
      return;
    }
    if ((action === "PROGRAM" || action === "VERIFY") && !state.fileBytes) {
      log(`ERROR: Drop or select a .bin/.elf/.upkg file before ${action}.`);
      appendAuditLog("error", action, 'err=3 reason="No firmware loaded"');
      setLed("red");
      return;
    }

    const m = currentManifest();
    const batch = currentBatchConfig();
    if (action === "PROGRAM" && m.serial.enabled && batch.next_id > batch.end_id) {
      log(`BATCH COMPLETE: next_id (${batch.next_id}) > end_id (${batch.end_id}). Update Batch range on Tab 2.`);
      appendAuditLog("error", "PROGRAM", `batch=${batch.batch_name} reason="Batch end_id reached (${batch.end_id})"`);
      setLed("amber");
      return;
    }

    const usesHv = (action === "HV_UNLOCK" || (action === "PROGRAM" && m.hv_updi_unlock));
    if (usesHv && $("btn-hv-unlock").disabled) {
      log("BLOCKED: 12V HV is disabled for the currently selected IC/protocol.");
      setLed("red");
      return;
    }

    if (action === "PROGRAM" || action === "HV_UNLOCK" || action === "ERASE") {
      const details = [
        `Action:   ${action}`,
        `Target:   ${m.target_family} (${m.protocol.toUpperCase()})`,
        action === "PROGRAM" ? `File:     ${state.fileName} (${formatBytes(state.fileBytes.length)})` : null,
        action === "PROGRAM" ? `CRC32:    ${hex32(state.fileCrc32)}` : null,
        (action === "PROGRAM" && m.serial.enabled) ? `Batch:    ${batch.batch_name} (ID ${batch.next_id} / ${batch.end_id})` : null,
        `12V HV:   ${usesHv ? "YES (12.0V pulse)" : "NO"}`
      ].filter(Boolean).join("\n");

      const ok = await askConfirm({
        title: `Are you sure? — ${action}`,
        body: details,
        hvWarning: usesHv,
        okLabel: action === "HV_UNLOCK" ? "Fire 12V Pulse" : `Yes, ${action}`
      });
      if (!ok) {
        log(`Cancelled ${action}.`);
        return;
      }
    }

    state.busy = true;
    setLed("blue");
    const t0 = performance.now();

    log(`Starting ${action} via ${m.protocol.toUpperCase()} (${m.target_family})...`);
    if (m.i2c_pullups) log("PB9: Onboard 4.7k I²C pull-ups ENABLED (U14/U15)");
    if (usesHv) {
      $("tel-hv").textContent = "12.04 V";
      log("MT3608 12V boost verified (12.04 V) -> DG419DY pulse 500 us -> OFF");
    }

    const steps = action === "PROGRAM"
      ? [[20, "Checking VREF & IDCODE..."], [45, "Erasing target..."], [75, "Flashing payload..."], [95, "Verifying CRC32..."], [100, "PASS — Logged to /programming.log"]]
      : [[40, `Running ${action}...`], [100, `${action} complete`]];

    for (const [pct, txt] of steps) {
      setProgress(pct, txt);
      await new Promise((r) => setTimeout(r, 180));
    }

    $("tel-hv").textContent = "OFF (0.1 V)";
    const dur = Math.round(performance.now() - t0);
    const pkg = state.fileName || `${m.name}.upkg`;

    let serialDetail = "";
    if (action === "PROGRAM" && m.serial.enabled) {
      const serial = `${batch.prefix}${String(batch.next_id).padStart(batch.width, "0")}`;
      serialDetail = ` serial=${serial} batch=${batch.batch_name}(${batch.next_id}/${batch.end_id})`;
      $("ser-next").value = batch.next_id + 1;
    }

    const level = (action === "IDENTIFY" || action === "HV_UNLOCK") ? "info" : "success";
    appendAuditLog(
      level,
      action,
      `pkg=${pkg} proto=${m.protocol.toUpperCase()} target=${m.target_family}${serialDetail} id=${m.expected_idcode || "0x2BA01477"} uid=003A0021-3132510A-20363851 vref=3302mV hv=${usesHv ? 1 : 0} dur=${dur}ms crc=${hex32(state.fileCrc32)}`
    );

    log(`${action} DONE in ${dur} ms${serialDetail}`);
    setLed("green");
    state.busy = false;
  }

  async function initData() {
    // Try loading devices.json from server root or repo root
    for (const url of ["/devices.json", "../devices.json"]) {
      try {
        const res = await fetch(url, { signal: AbortSignal.timeout(600) });
        if (res.ok) {
          const d = await res.json();
          if (Array.isArray(d.devices) && d.devices.length) {
            state.devices = d.devices;
            log(`Loaded ${d.devices.length} IC profiles from ${url}`);
            break;
          }
        }
      } catch { /* fallback */ }
    }
    populateDeviceDropdown();
    applyDevice(state.devices[0]);

    try {
      const res = await fetch("/api/status", { signal: AbortSignal.timeout(600) });
      if (res.ok) {
        const d = await res.json();
        state.live = true;
        $("tel-link").textContent = "LIVE PROBE";
        $("tel-link").className = "badge badge-live";
        $("tel-vref").textContent = `${(d.vref_mv / 1000).toFixed(2)} V`;
        appendAuditLog("info", "CONNECT", "mode=live_wifi");
        return;
      }
    } catch { /* local simulator */ }
    appendAuditLog("info", "BOOT", "mode=local_simulator devices=" + state.devices.length);
  }

  // Event bindings
  $("preset-select").addEventListener("change", () => applyDevice(state.devices[Number($("preset-select").value)]));
  $("protocol-select").addEventListener("change", updateHvGating);

  const dz = $("dropzone");
  const fi = $("file-input");
  dz.addEventListener("click", () => fi.click());
  dz.addEventListener("dragover", (e) => { e.preventDefault(); dz.classList.add("dragover"); });
  dz.addEventListener("dragleave", () => dz.classList.remove("dragover"));
  dz.addEventListener("drop", (e) => { e.preventDefault(); dz.classList.remove("dragover"); handleFile(e.dataTransfer.files[0]); });
  fi.addEventListener("change", () => handleFile(fi.files[0]));

  function saveToSd(name, bytes) {
    const nowStr = new Date().toISOString().slice(0, 16).replace("T", " ");
    const existing = state.sdFiles.find((f) => f.name === name);
    if (existing) { existing.size = bytes.length; existing.modified = nowStr; existing.data = bytes; }
    else state.sdFiles.unshift({ name, size: bytes.length, modified: nowStr, data: bytes });
    renderSdFiles();
  }

  $("btn-export-upkg").addEventListener("click", () => {
    if (!state.fileBytes) return;
    const m = currentManifest();
    const tar = buildUstarTar([
      { name: "manifest.json", data: new TextEncoder().encode(JSON.stringify(m, null, 2) + "\n") },
      { name: "firmware.bin", data: state.fileBytes }
    ]);
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([tar], { type: "application/x-tar" }));
    a.download = `${m.name}.upkg`;
    a.click();
    appendAuditLog("info", "EXPORT_UPKG", `file=${m.name}.upkg bytes=${tar.length}`);
  });

  $("btn-save-sd").addEventListener("click", () => {
    if (!state.fileBytes) return;
    const m = currentManifest();
    const tar = buildUstarTar([
      { name: "manifest.json", data: new TextEncoder().encode(JSON.stringify(m, null, 2) + "\n") },
      { name: "firmware.bin", data: state.fileBytes }
    ]);
    saveToSd(`${m.name}.upkg`, tar);
    appendAuditLog("info", "SD_SAVE", `file=${m.name}.upkg bytes=${tar.length}`);
    log(`Saved /${m.name}.upkg to microSD root.`);
  });

  $("btn-save-batch-sd").addEventListener("click", () => {
    const b = currentBatchConfig();
    const name = b.package.replace(/\.upkg$/, ".batch.json");
    const bytes = new TextEncoder().encode(JSON.stringify(b, null, 2) + "\n");
    saveToSd(name, bytes);
    appendAuditLog("info", "SD_SAVE_BATCH", `file=${name} range=${b.start_id}..${b.end_id}`);
    log(`Saved /${name} (${b.start_id}..${b.end_id}) to microSD root.`);
  });

  $("btn-export-batch").addEventListener("click", () => {
    const b = currentBatchConfig();
    const name = b.package.replace(/\.upkg$/, ".batch.json");
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([JSON.stringify(b, null, 2) + "\n"], { type: "application/json" }));
    a.download = name;
    a.click();
  });

  $("btn-preview-manifest").addEventListener("click", () => {
    const pre = $("manifest-preview");
    pre.textContent = JSON.stringify(currentManifest(), null, 2);
    pre.classList.remove("hidden");
  });

  $("btn-identify").addEventListener("click", () => runAction("IDENTIFY"));
  $("btn-program").addEventListener("click", () => runAction("PROGRAM"));
  $("btn-verify").addEventListener("click", () => runAction("VERIFY"));
  $("btn-erase").addEventListener("click", () => runAction("ERASE"));
  $("btn-hv-unlock").addEventListener("click", () => runAction("HV_UNLOCK"));

  $("rep-filter").addEventListener("change", renderAuditLog);
  $("rep-search").addEventListener("input", renderAuditLog);
  $("btn-download-log").addEventListener("click", () => {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([buildAuditLogText()], { type: "text/plain" }));
    a.download = "programming.log";
    a.click();
  });
  $("btn-clear-log").addEventListener("click", () => { state.logEntries = []; renderAuditLog(); });

  $("btn-sd-upload").addEventListener("click", () => $("sd-upload-input").click());
  $("sd-upload-input").addEventListener("change", (e) => {
    for (const file of e.target.files) {
      const r = new FileReader();
      r.onload = () => {
        const bytes = new Uint8Array(r.result);
        saveToSd(file.name, bytes);
        appendAuditLog("info", "SD_UPLOAD", `file=${file.name} bytes=${bytes.length}`);
      };
      r.readAsArrayBuffer(file);
    }
    e.target.value = "";
  });

  $("btn-sd-msc").addEventListener("click", () => {
    state.mscActive = !state.mscActive;
    $("btn-sd-msc").textContent = state.mscActive ? "Exit USB MSC" : "Enter USB MSC";
    $("tel-sd").textContent = state.mscActive ? "USB MSC" : "MOUNTED";
    setLed(state.mscActive ? "amber" : "green");
    appendAuditLog("info", "USB_MSC", `active=${state.mscActive ? 1 : 0}`);
  });

  renderSdFiles();
  initData();
})();
