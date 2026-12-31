"""Exercise the production OPDS mutations with an SD write failure."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/OpdsServerStore.cpp").read_text()
methods = source[source.index("bool OpdsServerStore::addServer"):source.index("const OpdsServer* OpdsServerStore::getServer")]
test = r"""
#include <cassert>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#define LOG_DBG(...)
struct OpdsServer { std::string name; };
struct OpdsServerStore {
  static constexpr size_t MAX_SERVERS = 8;
  std::vector<OpdsServer> servers;
  bool isFull() const { return servers.size() >= MAX_SERVERS; }
  bool writable = true;
  bool saveToFile() const { return writable; }
  bool addServer(const OpdsServer&);
  bool updateServer(size_t, const OpdsServer&);
  bool removeServer(size_t);
};
""" + methods + r"""
int main() {
  OpdsServerStore store;
  assert(store.addServer({"A"}) && store.addServer({"B"}));
  store.writable = false;
  assert(!store.addServer({"C"}) && store.servers.size() == 2);
  assert(!store.updateServer(0, {"New"}));
  assert(!store.removeServer(0));
  assert(store.servers.size() == 2 && store.servers[0].name == "A" && store.servers[1].name == "B");
  store.writable = true;
  assert(store.addServer({"C"}) && store.servers.size() == 3);
  assert(store.updateServer(0, {"New"}) && store.servers[0].name == "New");
  assert(store.removeServer(0) && store.servers.size() == 2);
  assert(store.servers[0].name == "B" && store.servers[1].name == "C");
}
"""
with tempfile.TemporaryDirectory() as work:
    path = Path(work) / "opds.cpp"
    path.write_text(test)
    binary = path.with_suffix("")
    subprocess.run(["c++", "-std=c++17", str(path), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
