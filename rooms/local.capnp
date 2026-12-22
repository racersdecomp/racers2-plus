# The room service on this computer, for tests (tools/rooms.py): Cloudflare's own workerd, no account.
using Workerd = import "/workerd/workerd.capnp";

const config :Workerd.Config = (
  services = [(name = "main", worker = .rooms), (name = "store", disk = (writable = true))], # --directory-path: a temporary one
  sockets = [(name = "http", address = "127.0.0.1:0", http = (), service = "main")],
);

const rooms :Workerd.Worker = (
  modules = [(name = "worker.js", esModule = embed "worker.js")],
  compatibilityDate = "2026-12-01",
  bindings = [
    (name = "ROOMS", durableObjectNamespace = "Room"),
    (name = "LIMITS", durableObjectNamespace = "Limit"),
    (name = "SERVERS", fromEnvironment = "SERVERS"),
    (name = "ATTEMPTS", fromEnvironment = "ATTEMPTS"),
    (name = "MISSES", fromEnvironment = "MISSES"),
    (name = "GRACE", fromEnvironment = "GRACE"),
  ],
  durableObjectNamespaces = [
    (className = "Room", uniqueKey = "room", enableSql = true),
    (className = "Limit", uniqueKey = "limit", enableSql = true),
  ],
  durableObjectStorage = (localDisk = "store"), # in memory, a room would be lost when it sleeps
);
