// SPIKE B: hosts Mozc's SessionHandler inside the IBus engine process.

#ifndef MOZC_UNIX_IBUS_IN_PROCESS_CLIENT_H_
#define MOZC_UNIX_IBUS_IN_PROCESS_CLIENT_H_

#include <memory>

#include "client/client_interface.h"

namespace mozc {
namespace ibus {

// Returns a client whose "IPC" is a function call into a SessionHandler that
// lives in this process. No server process is started and no socket is opened.
std::unique_ptr<client::ClientInterface> CreateInProcessClient();

// Returns true if the config file changed on disk since the last call.
bool ConfigFileChanged();

}  // namespace ibus
}  // namespace mozc

#endif  // MOZC_UNIX_IBUS_IN_PROCESS_CLIENT_H_
