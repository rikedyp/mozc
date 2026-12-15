// SPIKE B: hosts Mozc's SessionHandler inside the IBus engine process.

#include "unix/ibus/in_process_client.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <memory>
#include <string>

#include "absl/log/log.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "apl/default_config.h"
#include "base/config_file_stream.h"
#include "base/version.h"
#include "client/client_impl.h"
#include "client/server_launcher.h"
#include "config/config_handler.h"
#include "engine/engine_factory.h"
#include "ipc/ipc.h"
#include "protocol/commands.pb.h"
#include "session/session_handler.h"

namespace mozc {
namespace ibus {
namespace {

// What mozc_server.cc / session_server.cc did at startup, minus the things
// that only make sense for a separate process: the "server" ProcessMutex, the
// IPCServer, the NamedEventNotifier and the session watch dog (which talks to
// the server through its own IPC client).
SessionHandler* GetSessionHandler() {
  static SessionHandler* handler = []() {
    apl::MaybeEnableDefaultLayout();
    return new SessionHandler(EngineFactory::Create().value());
  }();
  return handler;
}

class InProcessIpcClient : public IPCClientInterface {
 public:
  InProcessIpcClient() : version_(Version::GetMozcVersion()) {}

  bool Connected() const override { return true; }

  bool Call(absl::string_view request, std::string* response,
            absl::Duration timeout) override {
    commands::Command command;
    if (!command.mutable_input()->ParseFromString(request)) {
      LOG(WARNING) << "Invalid request";
      return false;
    }
    if (!GetSessionHandler()->EvalCommand(&command)) {
      LOG(WARNING) << "EvalCommand() returned false";
      return false;
    }
    return command.output().SerializeToString(response);
  }

  uint32_t GetServerProtocolVersion() const override {
    return IPC_PROTOCOL_VERSION;
  }
  absl::string_view GetServerProductVersion() const override {
    return version_;
  }
  uint32_t GetServerProcessId() const override { return ::getpid(); }
  IPCErrorType GetLastIPCError() const override { return IPC_NO_ERROR; }

 private:
  const std::string version_;
};

class InProcessIpcClientFactory : public IPCClientFactoryInterface {
 public:
  std::unique_ptr<IPCClientInterface> NewClient(
      absl::string_view name, absl::string_view path_name) override {
    return std::make_unique<InProcessIpcClient>();
  }
  std::unique_ptr<IPCClientInterface> NewClient(
      absl::string_view name) override {
    return std::make_unique<InProcessIpcClient>();
  }
};

class NoServerLauncher : public client::ServerLauncherInterface {
 public:
  bool StartServer(client::ClientInterface* client) override { return true; }
  bool ForceTerminateServer(absl::string_view name) override { return true; }
  bool WaitServer(uint32_t pid) override { return true; }
  void OnFatal(ServerErrorType type) override {
    LOG(ERROR) << "In-process session handler error: " << type;
  }
  std::string server_program() const override { return ""; }
  void set_suppress_error_dialog(bool suppress) override {}
};

}  // namespace

std::unique_ptr<client::ClientInterface> CreateInProcessClient() {
  static InProcessIpcClientFactory* factory = new InProcessIpcClientFactory;
  auto client = std::make_unique<client::ClientImpl>();
  client->SetIPCClientFactory(factory);
  client->SetServerLauncher(std::make_unique<NoServerLauncher>());
  return client;
}

bool ConfigFileChanged() {
  static struct timespec last_mtime = {};
  static off_t last_size = -1;
  const std::string path = ConfigFileStream::GetFileName(
      config::ConfigHandler::GetConfigFileNameForTesting());
  struct stat st;
  if (::stat(path.c_str(), &st) != 0) {
    return false;
  }
  const bool changed = st.st_mtim.tv_sec != last_mtime.tv_sec ||
                       st.st_mtim.tv_nsec != last_mtime.tv_nsec ||
                       st.st_size != last_size;
  last_mtime = st.st_mtim;
  last_size = st.st_size;
  if (changed) {
    // Nothing in Mozc re-reads config1.db at run time (the config dialog
    // sends SET_CONFIG over IPC instead), so do it here.
    config::ConfigHandler::Reload();
  }
  return changed;
}

}  // namespace ibus
}  // namespace mozc
