// SPDX-License-Identifier: GPL-3.0-or-later

let port = null;
let selected = null;
let busy = false;
let fileSelection = 0;

function refresh() {
  $("firmware").disabled = busy;
  $("pick").disabled = busy || !("serial" in navigator);
  $("flash").disabled = busy || !selected || !port;
}

$("firmware").addEventListener("change", async event => {
  const file = event.target.files[0];
  const selection = ++fileSelection;
  const info = $("fileinfo");
  selected = null;
  refresh();
  if (!file) {
    info.className = "info muted";
    info.textContent = "Choose the firmware .bin to send.";
    return;
  }
  info.className = "info muted";
  info.textContent = "Reading " + file.name + "…";
  try {
    if (!/\.bin$/i.test(file.name) || !file.size) throw new Error("Choose a non-empty .bin file.");
    const firmware = new Uint8Array(await file.arrayBuffer());
    const hash = await sha256hex(firmware);
    if (selection !== fileSelection) return;
    // The YMODEM header needs room for both ASCII filename and size.
    const maxStem = 122 - String(firmware.length).length;
    const stem = file.name.slice(0, -4).replace(/[^\x20-\x7e]/g, "_");
    const headerName = (stem || "firmware").slice(0, maxStem) + file.name.slice(-4);
    selected = {firmware, name: file.name, headerName};
    info.className = "info o";
    info.textContent = file.name + " · " + firmware.length.toLocaleString("en-US")
      + " bytes\nSHA-256 " + hash;
    say("Selected " + file.name + " (SHA-256 " + hash + ").");
  } catch (error) {
    if (selection !== fileSelection) return;
    info.className = "info e";
    info.textContent = error.message;
  }
  refresh();
});

$("pick").addEventListener("click", async () => {
  try {
    port = await navigator.serial.requestPort();
    const info = port.getInfo();
    $("portinfo").textContent = info.usbVendorId
      ? "USB " + info.usbVendorId.toString(16).padStart(4, "0") + ":"
        + (info.usbProductId || 0).toString(16).padStart(4, "0")
      : "Port selected";
    $("portinfo").className = "o";
    say("Port selected.");
  } catch (error) {
    if (error.name !== "NotFoundError") say("Port: " + error.message, "e");
  }
  refresh();
});

$("flash").addEventListener("click", async () => {
  if (busy || !selected || !port) return;
  const {firmware, name, headerName} = selected;
  if (!confirm("Flash " + name + " (" + firmware.length.toLocaleString("en-US")
    + " bytes) to the radio on the selected port?")) return;
  busy = true;
  refresh();
  $("prog").value = 0;
  $("status").textContent = "Flashing…";
  $("status").className = "muted";
  say("Flashing " + name + ".");
  try {
    await flash(port, firmware, headerName, (blocks, total, seconds) => {
      const percent = Math.floor(100 * blocks / total);
      $("prog").value = percent;
      $("proginfo").textContent = percent + "% · block " + blocks + "/" + total
        + " · " + seconds.toFixed(0) + " s";
    });
    $("status").textContent = "Done";
    $("status").className = "o";
    say("Transfer complete. Check Radio Information on the radio.", "o");
  } catch (error) {
    $("status").textContent = "Failed";
    $("status").className = "e";
    say("Flash failed: " + error.message, "e");
  } finally {
    busy = false;
    refresh();
  }
});

$("clear").addEventListener("click", () => {
  logText = "";
  logEl.textContent = "";
});
$("save").addEventListener("click", () => {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob([logText], {type: "text/plain"}));
  link.download = "tempest-direct-flash.log";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
});

$("nosupport").hidden = "serial" in navigator;
refresh();
