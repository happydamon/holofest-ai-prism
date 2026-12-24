#ifndef HOLOFEST_MCP_H
#define HOLOFEST_MCP_H

class McpServer;

namespace holofest {

// Registers the 4 HoloFest voice-control MCP tools:
//   - self.holofest.switch_theme(theme_id)
//   - self.holofest.trigger_effect(effect)
//   - self.holofest.set_prism_mode(enable)
//   - self.holofest.get_status()
void RegisterHoloFestMcpTools(McpServer& mcp_server);

}  // namespace holofest

#endif  // HOLOFEST_MCP_H
