#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a local Web Serial flasher for prebuilt firmware images."""
import argparse
from pathlib import Path


def render(source, controls):
    # Keep the upstream styles, logging and YMODEM implementation byte for byte.
    head, body = source.split('<body>', 1)
    body = body.split('<main>', 1)[1].split('</main>', 1)[0]
    tail = body[body.index('  <div class="card">\n    <div class="row"><label class="k">Port'):].split('  <div class="card">\n    <b>How to flash</b>', 1)[0]
    upstream = source.split('<script>\n"use strict";', 1)[1]
    ui = upstream.split('// ------------------------------------------------------------------ stock patcher', 1)[0]
    transport = upstream.split('// ------------------------------------------------------------------ serial wrapper', 1)[1].split('// ------------------------------------------------------------------ UI', 1)[0]
    header = head.replace('<title>Tempest Flasher</title>', '<title>Tempest Direct BIN Flasher</title>')
    if header == head:
        raise ValueError('The upstream flasher title changed')
    file_picker = """<body>
<main>
  <h1>Tempest Direct BIN Flasher</h1>
  <p>Send a prebuilt firmware image over your programming cable.</p>
  <div id="nosupport" class="card e" hidden>Open this file in Chrome or Edge to use Web Serial.</div>
  <div class="card">
    <div class="row"><label class="k" for="firmware">Firmware</label><input type="file" id="firmware" accept=".bin"></div>
    <div id="fileinfo" class="info muted">Choose the firmware .bin to send.</div>
  </div>
"""
    return header + file_picker + tail + '</main>\n<script>\n"use strict";' + ui + transport + controls + '\n</script>\n</body>\n</html>\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, help='path to the standalone HTML file')
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    page = render((source / 'index.html').read_text(encoding='utf-8'),
                  (source / 'direct-ui.js').read_text(encoding='utf-8'))
    args.output.write_text(page, encoding='utf-8', newline='\n')
    print(args.output)


if __name__ == '__main__':
    main()
