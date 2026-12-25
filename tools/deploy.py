import ftplib
import io
import os
import socket
import struct
import sys
import time

FTP_PORT = 2121
FOLDER = "/data/nexHEN/plugins"
FTP_TIMEOUT = 8
PROBE_TIMEOUT = 1.0
DISCOVERY_WAIT = 1.5
DISCOVERY_REPEATS = 2
PROBE_NAME = "codx_deploy_probe.txt"
DISCOVERY = (
    ("ps4", 987, "00020020"),
    ("ps5", 9302, "00030010"),
)


def extra_hosts():
    value = os.environ.get("CODX_CONSOLE", "").strip()

    return [part.strip() for part in value.replace(",", " ").split() if part.strip()]


def local_networks():
    networks = []

    try:
        import psutil

        for addresses in psutil.net_if_addrs().values():
            for address in addresses:
                if address.family != socket.AF_INET or not address.netmask:
                    continue

                ip = address.address

                if ip.startswith("127.") or ip.startswith("169.254."):
                    continue

                ip_parts = [int(part) for part in ip.split(".")]
                mask_parts = [int(part) for part in address.netmask.split(".")]
                broadcast = ".".join(str(ip_parts[i] | (255 - mask_parts[i])) for i in range(4))
                networks.append((ip, broadcast))
    except ImportError:
        for ip in socket.gethostbyname_ex(socket.gethostname())[2]:
            if not ip.startswith("127.") and not ip.startswith("169.254."):
                networks.append((ip, ip.rsplit(".", 1)[0] + ".255"))

    return networks


def parse_reply(text, address):
    lines = text.replace("\r", "").split("\n")

    if not lines or not lines[0].startswith("HTTP/1.1 "):
        return None

    fields = {}

    for line in lines[1:]:
        if ":" in line:
            key, value = line.split(":", 1)
            fields[key.strip().lower()] = value.strip()

    kind = fields.get("host-type", "").lower()

    if kind not in ("ps4", "ps5") or not fields.get("host-id"):
        return None

    return {
        "type": kind,
        "id": fields["host-id"],
        "name": fields.get("host-name") or "?",
        "ip": address,
        "awake": lines[0].split(" ")[1:2] == ["200"],
    }


def discover():
    found = {}

    for local_ip, broadcast in local_networks():
        for kind, port, version in DISCOVERY:
            try:
                sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
                sock.bind((local_ip, 0))
            except OSError:
                continue

            message = ("SRCH * HTTP/1.1\ndevice-discovery-protocol-version:%s\n" % version).encode("ascii")

            for _ in range(DISCOVERY_REPEATS):
                for target in (broadcast, "255.255.255.255"):
                    try:
                        sock.sendto(message, (target, port))
                    except OSError:
                        pass

            end = time.time() + DISCOVERY_WAIT

            while True:
                left = end - time.time()

                if left <= 0:
                    break

                sock.settimeout(left)

                try:
                    data, (address, _) = sock.recvfrom(2048)
                except socket.timeout:
                    break
                except OSError:
                    continue

                console = parse_reply(data.decode("utf-8", "replace"), address)

                if console and console["type"] == kind:
                    found[console["id"]] = console

            sock.close()

    return list(found.values())


def ftp_open(host):
    try:
        with socket.create_connection((host, FTP_PORT), timeout=PROBE_TIMEOUT):
            return True
    except OSError:
        return False


def connect(host):
    ftp = ftplib.FTP()
    ftp.connect(host, FTP_PORT, timeout=FTP_TIMEOUT)
    ftp.login("anonymous", "")
    return ftp


def remote_size(ftp, name):
    try:
        ftp.voidcmd("TYPE I")
        return ftp.size(name)
    except ftplib.Error:
        return None


def remove(ftp, name):
    try:
        ftp.voidcmd("DELE " + name)
        return True
    except ftplib.Error:
        return False


def unpacked_size(data):
    start = data.find(b"\x7fELF", 0, 4096)

    if start < 0:
        return len(data)

    table = start + struct.unpack_from("<Q", data, start + 32)[0]
    entry_size, count = struct.unpack_from("<HH", data, start + 54)
    size = 0

    for i in range(count):
        entry = struct.unpack_from("<IIQQQQQQ", data, table + i * entry_size)
        size = max(size, entry[2] + entry[5])

    return size


def send(ftp, name, data):
    temp = name + ".upload"

    ftp.cwd(FOLDER)
    remove(ftp, temp)
    ftp.storbinary("STOR " + temp, io.BytesIO(data))

    stored = remote_size(ftp, temp)

    if stored is not None and stored not in (len(data), unpacked_size(data)):
        remove(ftp, temp)
        raise ftplib.Error("the copy on the console is only %d of %d bytes" % (stored, len(data)))

    try:
        ftp.rename(temp, name)
    except ftplib.Error:
        remove(ftp, name)
        ftp.rename(temp, name)


def deliver(target, name, data, probe):
    ftp = connect(target["ip"])

    try:
        send(ftp, name, data)

        if probe:
            ftp.cwd(FOLDER)
            remove(ftp, name)
            print("deploy: %s accepts uploads to %s" % (label(target), FOLDER))
        else:
            print("deploy: copied %s (%d bytes) to %s:%s, restart the game to load it" % (name, len(data), label(target), FOLDER))
    finally:
        try:
            ftp.quit()
        except (OSError, ftplib.Error):
            pass


def label(target):
    if target.get("name"):
        return "%s %s (%s)" % (target["type"].upper(), target["name"], target["ip"])

    return target["ip"]


def targets():
    consoles = discover()
    chosen = []
    seen = set()

    for console in consoles:
        if not console["awake"]:
            print("deploy: %s is in rest mode, skipped" % label(console))
            continue

        if not ftp_open(console["ip"]):
            print("deploy: %s is awake but FTP %d is not open, skipped" % (label(console), FTP_PORT))
            continue

        chosen.append(console)
        seen.add(console["ip"])

    for host in extra_hosts():
        if host.lower() == "off" or host in seen:
            continue

        if ftp_open(host):
            chosen.append({"type": "", "name": "", "ip": host})
            seen.add(host)

    return consoles, chosen


def run(arguments):
    probe = len(arguments) > 0 and arguments[0] == "--probe"

    if probe:
        name = PROBE_NAME
        data = b"CoD-x deploy probe\n"
    else:
        if len(arguments) < 1 or not os.path.isfile(arguments[0]):
            print("deploy: no file to copy")
            return

        name = os.path.basename(arguments[0])

        with open(arguments[0], "rb") as handle:
            data = handle.read()

    if any(host.lower() == "off" for host in extra_hosts()):
        print("deploy: turned off by CODX_CONSOLE")
        return

    consoles, chosen = targets()

    if not chosen:
        print("deploy: %d console(s) answered discovery, none awake with FTP %d open; nothing was updated" % (len(consoles), FTP_PORT))
        return

    updated = 0

    for target in chosen:
        try:
            deliver(target, name, data, probe)
            updated += 1
        except (OSError, EOFError, ftplib.Error) as problem:
            print("deploy: %s was not updated (%s)" % (label(target), problem))

    print("deploy: %d of %d console(s) updated" % (updated, len(chosen)))


def main():
    try:
        run(sys.argv[1:])
    except (OSError, EOFError, ftplib.Error) as problem:
        print("deploy: the consoles were not updated (%s)" % problem)

    return 0


if __name__ == "__main__":
    sys.exit(main())
