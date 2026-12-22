#!/usr/bin/env python3
"""
Stateful Mock MES / SFIS server for Parrot AOI V2 (supports Round-Trip POST -> GET).

Features:
  - Stores records in memory by `serial` and `request_id` (thread-safe).
  - Supports POST (submit inspection) and GET (?serial=... or ?request_id=...).
  - Returns full 10-field structured schema:
      request_id, machine_id, product_id, frame_id, model_id,
      model_version, status (OK/NG/ERROR), defects[], processing_ms, error_code
  - Supports --response-format json|xml|text so ALL 3 client parsers can be tested.
  - Combines --mode + --delay cleanly and logs to both stdout and logs/mock_mes.log.

Auto mode rules (case-insensitive on serial):
  - "TIMEOUT"      -> sleep 7.0s, status=OK
  - "SLOW"         -> sleep 3.5s, status=OK
  - "NG"           -> HTTP 200, status="NG", defects=[...], error_code="DEFECT_DETECTED"
  - "FAIL_STATION" -> HTTP 200, status="ERROR", error_code="Sai ma tram"
  - "FAIL_PREV"    -> HTTP 200, status="ERROR", error_code="Chua qua tram truoc"
  - anything else  -> HTTP 200, status="OK", error_code=""
"""

import argparse
import json
import logging
import os
import re
import threading
import time
import urllib.parse
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from xml.sax.saxutils import escape

MAX_BODY_BYTES = 1024 * 1024  # 1 MiB guard

STORE_LOCK = threading.Lock()
STORE_BY_SERIAL = {}
STORE_BY_REQ_ID = {}


def setup_logger(log_path: str) -> logging.Logger:
    logger = logging.getLogger("mock_mes")
    logger.setLevel(logging.INFO)
    logger.handlers.clear()

    fmt = logging.Formatter("[%(asctime)s] %(message)s", "%Y-%m-%d %H:%M:%S")
    ch = logging.StreamHandler()
    ch.setFormatter(fmt)
    logger.addHandler(ch)

    if log_path:
        os.makedirs(os.path.dirname(os.path.abspath(log_path)), exist_ok=True)
        fh = logging.FileHandler(log_path, encoding="utf-8")
        fh.setFormatter(fmt)
        logger.addHandler(fh)
    return logger


LOGGER = setup_logger("logs/mock_mes.log")


def parse_incoming(raw_body: str, content_type: str) -> dict:
    ct = (content_type or "").lower()
    if "json" in ct or raw_body.lstrip().startswith("{"):
        try:
            obj = json.loads(raw_body)
            if isinstance(obj, dict):
                return obj
        except Exception:
            pass
    if "x-www-form-urlencoded" in ct:
        qs = urllib.parse.parse_qs(raw_body)
        return {k: v[0] for k, v in qs.items() if v}

    # XML fallback
    out = {}
    for tag, key in [
        ("RequestId", "request_id"),
        ("MachineId", "machine_id"),
        ("ProductId", "product_id"),
        ("FrameId", "frame_id"),
        ("ModelId", "model_id"),
        ("ModelVersion", "model_version"),
        ("Status", "status"),
        ("ProcessingMs", "processing_ms"),
        ("ErrorCode", "error_code"),
        ("Serial", "serial"),
        ("FccId", "fcc_id"),
    ]:
        m = re.search(rf"<{tag}>([^<]*)</{tag}>", raw_body, re.IGNORECASE)
        if m:
            out[key] = m.group(1)
    return out


def format_response(record: dict, fmt: str) -> tuple[bytes, str]:
    if fmt == "text":
        st = record.get("status", "ERROR")
        err = record.get("error_code", "")
        if st == "OK" and not err:
            text = "1 OK"
        else:
            text = f"0 {err or st}"
        return text.encode("utf-8"), "text/plain; charset=utf-8"

    if fmt == "xml":
        defects_xml = []
        for d in record.get("defects", []):
            bbox = d.get("bbox", [0, 0, 0, 0])
            bbox_str = ",".join(str(v) for v in bbox)
            defects_xml.append(
                "<Defect>"
                f"<Class>{escape(str(d.get('class', '')))}</Class>"
                f"<Confidence>{float(d.get('confidence', 0.0)):.4f}</Confidence>"
                f"<BBox>{bbox_str}</BBox>"
                "</Defect>"
            )
        xml = (
            '<?xml version="1.0" encoding="utf-8"?>'
            "<MesResponse>"
            f"<request_id>{escape(str(record.get('request_id', '')))}</request_id>"
            f"<machine_id>{escape(str(record.get('machine_id', '')))}</machine_id>"
            f"<product_id>{escape(str(record.get('product_id', '')))}</product_id>"
            f"<frame_id>{int(record.get('frame_id', 0))}</frame_id>"
            f"<model_id>{escape(str(record.get('model_id', '')))}</model_id>"
            f"<model_version>{escape(str(record.get('model_version', '')))}</model_version>"
            f"<status>{escape(str(record.get('status', 'ERROR')))}</status>"
            f"<processing_ms>{int(record.get('processing_ms', 0))}</processing_ms>"
            f"<error_code>{escape(str(record.get('error_code', '')))}</error_code>"
            f"<serial>{escape(str(record.get('serial', '')))}</serial>"
            f"<Defects>{''.join(defects_xml)}</Defects>"
            "</MesResponse>"
        )
        return xml.encode("utf-8"), "application/xml; charset=utf-8"

    return (
        json.dumps(record, ensure_ascii=False).encode("utf-8"),
        "application/json; charset=utf-8",
    )


class MockMesHandler(BaseHTTPRequestHandler):
    mode = "auto"
    delay_sec = 0.0
    response_format = "json"

    def _write_reply(self, http_code: int, body: bytes, content_type: str):
        self.send_response(http_code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        try:
            self.wfile.write(body)
        except BrokenPipeError:
            LOGGER.warning("Client aborted connection (timeout/disconnect)")

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        qs = urllib.parse.parse_qs(parsed.query)
        serial = qs.get("serial", [""])[0].strip()
        req_id = qs.get("request_id", [""])[0].strip()
        fmt = qs.get("format", [self.response_format])[0].lower()

        if parsed.path.rstrip("/") == "/health":
            with STORE_LOCK:
                count = len(STORE_BY_SERIAL)
            body, ct = format_response(
                {"status": "OK", "stored_serials": count}, "json"
            )
            self._write_reply(200, body, ct)
            return

        with STORE_LOCK:
            record = None
            if serial and serial in STORE_BY_SERIAL:
                record = dict(STORE_BY_SERIAL[serial])
            elif req_id and req_id in STORE_BY_REQ_ID:
                record = dict(STORE_BY_REQ_ID[req_id])

        if self.delay_sec > 0:
            time.sleep(self.delay_sec)

        if not record:
            not_found = {
                "request_id": req_id,
                "machine_id": "",
                "product_id": "",
                "frame_id": 0,
                "model_id": "",
                "model_version": "",
                "status": "ERROR",
                "defects": [],
                "processing_ms": 0,
                "error_code": "NOT_FOUND",
                "serial": serial,
                "message": f"No stored record for serial={serial!r} request_id={req_id!r}",
            }
            LOGGER.warning("GET %s -> 404 NOT_FOUND", self.path)
            body, ct = format_response(not_found, fmt)
            self._write_reply(404, body, ct)
            return

        LOGGER.info(
            "GET %s -> 200 OK (serial=%s status=%s)",
            self.path,
            record.get("serial", ""),
            record.get("status", ""),
        )
        body, ct = format_response(record, fmt)
        self._write_reply(200, body, ct)

    def do_POST(self):
        try:
            length = int(self.headers.get("Content-Length", "0") or "0")
        except ValueError:
            length = 0

        if length < 0 or length > MAX_BODY_BYTES:
            err_rec = {
                "status": "ERROR",
                "error_code": "PAYLOAD_TOO_LARGE",
                "defects": [],
            }
            body, ct = format_response(err_rec, self.response_format)
            self._write_reply(413, body, ct)
            return

        raw_bytes = self.rfile.read(length)
        raw_text = raw_bytes.decode("utf-8", errors="replace")
        content_type = self.headers.get("Content-Type", "")
        data = parse_incoming(raw_text, content_type)
        serial = str(data.get("serial", "")).strip()

        LOGGER.info("POST %s (%s)\n%s", self.path, content_type, raw_text)

        mode = self.mode
        delay = self.delay_sec

        status = str(data.get("status", "OK")).upper()
        if status not in ("OK", "NG", "ERROR"):
            status = "OK"
        error_code = str(data.get("error_code", ""))
        defects = data.get("defects", [])
        if not isinstance(defects, list):
            defects = []

        if mode == "auto":
            upper = serial.upper()
            if "TIMEOUT" in upper:
                delay = max(delay, 7.0)
            elif "SLOW" in upper:
                delay = max(delay, 3.5)
            elif "FAIL_STATION" in upper:
                status = "ERROR"
                error_code = "Sai ma tram"
            elif "FAIL_PREV" in upper:
                status = "ERROR"
                error_code = "Chua qua tram truoc"
            elif "NG" in upper:
                status = "NG"
                error_code = "DEFECT_DETECTED"
                if not defects:
                    defects = [
                        {
                            "class": "ocr_mismatch",
                            "confidence": 0.87,
                            "bbox": [120, 48, 220, 92],
                        }
                    ]
        elif mode == "fail_station":
            status = "ERROR"
            error_code = "Sai ma tram"
        elif mode == "fail_prev":
            status = "ERROR"
            error_code = "Chua qua tram truoc"
        elif mode == "ng":
            status = "NG"
            error_code = "DEFECT_DETECTED"
            if not defects:
                defects = [
                    {
                        "class": "logo_mismatch",
                        "confidence": 0.61,
                        "bbox": [240, 120, 180, 180],
                    }
                ]
        elif mode == "slow":
            if delay <= 0:
                delay = 4.0

        if delay > 0:
            LOGGER.info("  -> sleeping %.1fs...", delay)
            time.sleep(delay)

        record = {
            "request_id": str(data.get("request_id") or uuid.uuid4()),
            "machine_id": str(
                data.get("machine_id") or data.get("device") or "AOI_STATION_01"
            ),
            "product_id": str(data.get("product_id") or data.get("product") or ""),
            "frame_id": int(data.get("frame_id") or 0),
            "model_id": str(data.get("model_id") or "aoi_ocr_logo"),
            "model_version": str(data.get("model_version") or "1.0.0"),
            "status": status,
            "defects": defects,
            "processing_ms": int(data.get("processing_ms") or 0),
            "error_code": error_code,
            "serial": serial,
            "fcc_id": str(data.get("fcc_id") or ""),
        }

        with STORE_LOCK:
            if serial:
                STORE_BY_SERIAL[serial] = record
            STORE_BY_REQ_ID[record["request_id"]] = record

        body, ct = format_response(record, self.response_format)
        LOGGER.info("  -> HTTP 200 status=%s error_code=%r", status, error_code)
        self._write_reply(200, body, ct)

    def log_message(self, format, *args):
        return


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=5000)
    parser.add_argument(
        "--mode",
        choices=["auto", "ok", "ng", "fail_station", "fail_prev", "slow"],
        default="auto",
    )
    parser.add_argument("--delay", type=float, default=0.0)
    parser.add_argument(
        "--response-format", choices=["json", "xml", "text"], default="json"
    )
    parser.add_argument("--log-file", default="logs/mock_mes.log")
    args = parser.parse_args()

    global LOGGER
    LOGGER = setup_logger(args.log_file)

    MockMesHandler.mode = args.mode
    MockMesHandler.delay_sec = args.delay
    MockMesHandler.response_format = args.response_format

    server = ThreadingHTTPServer((args.host, args.port), MockMesHandler)
    LOGGER.info(
        "Mock MES listening on http://%s:%d/api/mes/check (mode=%s, format=%s)",
        args.host,
        args.port,
        args.mode,
        args.response_format,
    )
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        LOGGER.info("Mock MES server stopped.")
        server.server_close()


if __name__ == "__main__":
    main()
