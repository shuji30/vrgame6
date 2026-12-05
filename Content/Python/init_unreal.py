# エディタ起動時に自動で実行される。Claude Code から操作できるよう Unreal MCP のサーバーを起動する(設計書 6章)
import unreal

unreal.SystemLibrary.execute_console_command(None, "ModelContextProtocol.StartServer")
unreal.log("PROVING NIGHT: Unreal MCP server start requested")
