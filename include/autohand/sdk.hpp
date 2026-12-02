#pragma once

#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <utility>
#include <vector>

namespace autohand {

// Performs idempotent eager initialization of the public SDK runtime.
void initialize();

class SdkError : public std::runtime_error {
 public:
  explicit SdkError(const std::string& message) : std::runtime_error(message) {}
};

class RequestTimeoutError : public SdkError {
 public:
  explicit RequestTimeoutError(const std::string& method)
      : SdkError("request timed out: " + method) {}
};

class RpcError : public SdkError {
 public:
  RpcError(int code, const std::string& message, std::string data = {});

  int code;
  std::string rpc_message;
  std::string data;
};

class StructuredOutputError : public SdkError {
 public:
  StructuredOutputError(const std::string& message, std::string raw_response);

  std::string raw_response;
};

struct Config {
  std::string cwd = ".";
  std::string cli_path;
  bool debug = false;
  std::chrono::milliseconds timeout{300000};
  bool unrestricted = false;
  bool auto_mode = false;
  bool auto_skill = false;
  bool auto_commit = false;
  bool bare = false;
  std::optional<bool> idle_logout;
  std::optional<bool> context_compact;
  std::optional<bool> agents_md_enable;
  bool agents_md_create = false;
  std::optional<std::string> agents_md_path;
  bool agents_md_auto_update = false;
  // Keep this run out of session history and synchronization.
  bool ephemeral = false;
  // Legacy compatibility field; use ephemeral to disable persistence.
  bool persist_session = false;
  std::optional<std::string> session_id;
  bool resume = false;
  bool continue_session = false;
  std::optional<std::string> session_path;
  std::optional<int> auto_save_interval;
  std::optional<int> max_tokens;
  std::optional<double> compression_threshold;
  std::optional<double> summarization_threshold;
  std::optional<int> max_iterations;
  std::optional<int> max_runtime_minutes;
  std::optional<double> max_cost;
  std::optional<std::string> model;
  std::optional<double> temperature;
  std::optional<std::string> system_prompt;
  std::optional<std::string> append_system_prompt;
  std::optional<std::string> fork_session;
  std::optional<std::string> display_language;
  std::optional<std::string> system_prompt_file;
  std::optional<std::string> append_system_prompt_file;
  std::optional<std::string> mcp_config;
  std::optional<std::string> agents;
  std::optional<std::string> plugin_dir;
  std::optional<std::string> feature_settings_json;
  // Native CLI provider, feature and session-awareness JSON for this process only.
  std::optional<std::string> run_settings;
  std::optional<int> port;
  std::optional<std::string> yolo;
  std::optional<int> yolo_timeout_seconds;
  std::vector<std::string> additional_directories;
  std::vector<std::string> skills;
  std::vector<std::string> skill_sources;
  bool install_missing_skills = false;
  std::vector<std::string> extra_args;
  std::map<std::string, std::string> environment;
  std::optional<std::string> provider;
  std::optional<std::string> api_key;
  std::optional<std::string> base_url;
  std::optional<std::string> autohand_ai_plan;

  bool no_daemon = false;
  std::optional<bool> sync_settings;
  std::optional<std::string> search_engine;
  std::optional<unsigned int> max_requests;
  std::optional<unsigned int> max_duration_seconds;
  std::optional<std::string> profile;
  std::vector<std::string> setting_overrides;
  std::vector<std::string> allowed_tools;
  std::vector<std::string> disallowed_tools;

  static Config from_environment();
  Config& with_cwd(std::string value);
  Config& with_cli_path(std::string value);
  Config& with_model(std::string value);
  Config& with_skill(std::string value);
  Config& with_instructions(std::string value);
  std::vector<std::string> cli_args() const;
  std::optional<std::string> run_settings_json() const;
};

struct GoalParams {
  std::optional<std::string> objective;
  std::optional<std::string> status;
  std::optional<long long> token_budget;
  std::optional<long long> time_budget_seconds;
  std::optional<long long> min_tokens_before_wrap_up;
  std::optional<long long> min_time_seconds_before_wrap_up;

  std::string to_json() const;
};

struct AutoresearchSubagentOptions {
  std::optional<bool> idea_generation;
  std::optional<bool> measurement_analysis;
  std::optional<bool> finalization;

  std::string to_json() const;
};

struct AutoresearchStartParams {
  std::string objective;
  std::optional<int> max_iterations;
  std::optional<long long> timeout_ms;
  std::optional<std::string> metric_name;
  std::optional<std::string> metric_unit;
  std::optional<std::string> direction;
  std::optional<std::string> measure_command;
  std::optional<std::string> measure_script;
  std::optional<std::string> checks_command;
  std::optional<std::string> checks_script;
  std::vector<std::string> files_in_scope;
  std::optional<AutoresearchSubagentOptions> subagents;
  std::optional<std::string> secondary_objectives_json;
  std::optional<std::string> constraints_json;
  std::optional<std::string> sampling_json;
  std::optional<std::string> retention_json;
  std::vector<std::string> environment_allowlist;

  std::string to_json() const;
};

struct AgentStepToolCall {
  std::optional<std::string> id;
  std::string tool;
  std::string args_json;
};

struct AgentStepToolResult {
  std::string tool;
  bool success;
  std::optional<std::string> output;
  std::optional<std::string> error;
};

// Tool results are persisted by the CLI before a step is reported.
struct AgentStep {
  int step_number;
  std::optional<std::string> thought;
  std::vector<AgentStepToolCall> tool_calls;
  std::vector<AgentStepToolResult> tool_results;
};

struct StopConditionContext {
  const std::vector<AgentStep> steps;
};

using StopConditionResult = std::variant<bool, std::shared_future<bool>>;
// Read-only cancellation state shared with a condition's host worker.
class CancellationToken {
 public:
  CancellationToken() = default;
  explicit CancellationToken(std::shared_ptr<const std::atomic<bool>> state) : state_(std::move(state)) {}
  bool stop_requested() const { return state_ && state_->load(); }

 private:
  std::shared_ptr<const std::atomic<bool>> state_;
};
// Predicates run on host workers; they never write to the CLI transport.
using StopCondition = std::function<StopConditionResult(const StopConditionContext&, CancellationToken)>;
StopCondition is_step_count(int count);
StopCondition has_tool_call(std::string tool_name);

struct StepEndEvent {
  std::string step_id;
  AgentStep step;
  std::string timestamp;
};

struct PromptOptions {
  std::string context_json;
  std::vector<std::string> image_json;
  std::optional<std::string> thinking_level;
  std::map<std::string, std::string> extra_json;
  std::vector<StopCondition> stop_when;

  std::string to_json(std::string_view message) const;
};

struct ResetResult {
  std::string session_id;
};

struct BrowserHandoffCreateParams {
  std::optional<std::string> extension_id;
  std::optional<std::string> install_url;
  std::string to_json() const;
};

struct BrowserHandoffCreateResult {
  std::string token;
  std::string session_id;
  std::string workspace_root;
  std::string created_at;
  std::string expires_at;
  std::string url;
};

struct BrowserHandoffAttachParams {
  std::string token;
  std::string to_json() const;
};

struct BrowserHandoffAttachResult {
  bool success = false;
  std::optional<std::string> session_id;
  std::optional<std::string> workspace_root;
  std::optional<long long> message_count;
};

struct AutomodeStartParams {
  std::string prompt;
  std::optional<long long> max_iterations;
  std::optional<std::string> completion_promise;
  std::optional<bool> use_worktree;
  std::optional<long long> checkpoint_interval;
  std::optional<long long> max_runtime;
  std::optional<double> max_cost;
  std::string to_json() const;
};

struct AutomodeStartResult {
  bool success = false;
  std::optional<std::string> session_id;
  std::optional<std::string> error;
};

enum class AutomodeSessionStatus { Running, Paused, Completed, Cancelled, Failed };

struct AutomodeCheckpoint {
  std::string commit;
  std::string message;
  std::string timestamp;
};

struct AutomodeState {
  std::string session_id;
  AutomodeSessionStatus status = AutomodeSessionStatus::Running;
  long long current_iteration = 0;
  long long max_iterations = 0;
  long long files_created = 0;
  long long files_modified = 0;
  std::optional<std::string> branch;
  std::optional<AutomodeCheckpoint> last_checkpoint;
};

struct AutomodeStatusResult {
  bool active = false;
  bool paused = false;
  std::optional<AutomodeState> state;
};

struct AutomodeOperationResult {
  bool success = false;
  std::optional<std::string> error;
};

struct AutomodeCancelParams {
  std::optional<std::string> reason;
  std::string to_json() const;
};

struct AutomodeGetLogParams {
  std::optional<long long> limit;
  std::string to_json() const;
};

struct AutomodeLogCheckpoint {
  std::string commit;
  std::string message;
};

struct AutomodeLogEntry {
  long long iteration = 0;
  std::string timestamp;
  std::vector<std::string> actions;
  std::optional<long long> tokens_used;
  std::optional<double> cost;
  std::optional<AutomodeLogCheckpoint> checkpoint;
};

struct AutomodeGetLogResult {
  bool success = false;
  std::vector<AutomodeLogEntry> iterations;
  std::optional<std::string> error;
};

struct CommunitySkill {
  std::string id;
  std::string name;
  std::string description;
  std::string category;
  std::vector<std::string> tags;
  std::optional<double> rating;
  std::optional<long long> download_count;
  std::optional<bool> is_featured;
  std::optional<bool> is_curated;
};

struct SkillCategory {
  std::string name;
  long long count = 0;
};

struct GetSkillsRegistryParams {
  std::optional<bool> force_refresh;
  std::string to_json() const;
};

struct GetSkillsRegistryResult {
  bool success = false;
  std::vector<CommunitySkill> skills;
  std::vector<SkillCategory> categories;
  std::optional<std::string> error;
};

enum class SkillInstallScope { User, Project };

struct InstallSkillParams {
  std::string skill_name;
  SkillInstallScope scope = SkillInstallScope::User;
  std::optional<bool> force;
  std::string to_json() const;
};

struct InstallSkillResult {
  bool success = false;
  std::optional<std::string> skill_name;
  std::optional<std::string> path;
  std::optional<std::string> error;
};

struct McpServerInfo {
  std::string name;
  std::string status;
  long long tool_count = 0;
};

// Effective subagent metadata returned by the running CLI session.
struct AgentInfo {
  std::string id;
  std::string name;
  std::string description;
  std::vector<std::string> tools;
  std::optional<std::string> model;
  std::optional<std::string> source;
  std::optional<std::string> extension_id;
  std::optional<std::string> extension_version;
  std::optional<std::string> extension_scope;
};

struct McpListServersResult {
  std::vector<McpServerInfo> servers;
};

struct McpListToolsParams {
  std::optional<std::string> server_name;
  std::string to_json() const;
};

struct McpToolInfo {
  std::string name;
  std::string description;
  std::string server_name;
};

struct McpListToolsResult {
  std::vector<McpToolInfo> tools;
};

enum class McpTransport { Stdio, Sse, Http };

struct McpServerConfigInfo {
  std::string name;
  McpTransport transport = McpTransport::Stdio;
  std::optional<std::string> command;
  std::vector<std::string> args;
  std::optional<std::string> url;
  std::map<std::string, std::string> env;
  std::map<std::string, std::string> headers;
  std::optional<bool> auto_connect;
};

struct McpGetServerConfigsResult {
  std::vector<McpServerConfigInfo> configs;
};

struct PermissionAcknowledgedResult {
  bool success = false;
};

struct DirectoryAccessResponseParams {
  std::string request_id;
  bool granted = false;
  std::string to_json() const;
};

struct DirectoryAccessResponseResult {
  bool success = false;
};

struct DirectoryAccessAcknowledgedResult {
  bool success = false;
};

struct AcceptAllChanges {};
struct RejectAllChanges {};
struct AcceptSelectedChanges {
  std::vector<std::string> selected_change_ids;
};
using ChangesDecision =
    std::variant<AcceptAllChanges, RejectAllChanges, AcceptSelectedChanges>;

struct ChangesDecisionParams {
  std::string batch_id;
  ChangesDecision decision;
  std::string to_json() const;
};

struct ChangeDecisionError {
  std::string change_id;
  std::string error;
};

struct ChangesDecisionResult {
  bool success = false;
  long long applied_count = 0;
  long long skipped_count = 0;
  std::vector<ChangeDecisionError> errors;
};

enum class SessionStatus { Active, Completed, Crashed };

struct SessionHistoryParams {
  std::optional<long long> page;
  std::optional<long long> page_size;
  std::string to_json() const;
};

struct SessionHistoryEntry {
  std::string session_id;
  std::string created_at;
  std::string last_active_at;
  std::string project_name;
  std::string model;
  long long message_count = 0;
  SessionStatus status = SessionStatus::Active;
};

struct SessionHistoryResult {
  std::vector<SessionHistoryEntry> sessions;
  long long current_page = 0;
  long long total_pages = 0;
  long long total_items = 0;
};

enum class SessionMessageRole { User, Assistant, System, Tool };

struct SessionToolCall {
  std::string id;
  std::string name;
  std::string args_json;
};

struct SessionMessage {
  std::string id;
  SessionMessageRole role = SessionMessageRole::User;
  std::string content;
  std::string timestamp;
  std::vector<SessionToolCall> tool_calls;
};

struct SessionDetails {
  std::string session_id;
  std::string project_name;
  std::string model;
  long long message_count = 0;
  SessionStatus status = SessionStatus::Active;
  std::string created_at;
  std::string last_active_at;
  std::optional<std::string> summary;
  std::vector<SessionMessage> messages;
  std::string workspace_root;
};

struct SessionLookupFailure {
  std::optional<std::string> error;
};

using SessionDetailsResult = std::variant<SessionDetails, SessionLookupFailure>;

struct SessionAttachParams {
  std::string session_id;
  std::string to_json() const;
};

struct SessionAttachResult {
  bool success = false;
  std::optional<std::string> session_id;
  std::optional<std::string> workspace_root;
  std::optional<long long> message_count;
  std::optional<std::string> error;
};

struct YoloSetParams {
  std::string pattern;
  std::optional<long long> timeout_seconds;
  std::string to_json() const;
};

struct YoloSetResult {
  bool success = false;
  std::optional<long long> expires_in;
};

struct McpObjectInputSchema {
  std::string properties_json = "{}";
  std::vector<std::string> required;
};

struct VscodeMcpTool {
  std::string name;
  std::string description;
  std::string server_name;
  std::optional<McpObjectInputSchema> input_schema;
};

struct SetVscodeMcpToolsParams {
  std::vector<VscodeMcpTool> tools;
  std::string to_json() const;
};

struct SetVscodeMcpToolsResult {
  bool success = false;
};

struct McpInvocationSuccess {
  std::optional<std::string> result_json;
};

struct McpInvocationFailure {
  std::string error;
};

using McpInvocationOutcome =
    std::variant<McpInvocationSuccess, McpInvocationFailure>;

struct McpInvocationResponseParams {
  std::string request_id;
  McpInvocationOutcome outcome;
  std::string to_json() const;
};

struct McpInvocationResponseResult {
  bool success = false;
};

struct LearnRecommendParams {
  std::optional<bool> deep;
  std::string to_json() const;
};

enum class SkillAuditStatus { Redundant, Outdated, Conflicting };

struct SkillAuditEntry {
  std::string skill;
  SkillAuditStatus status = SkillAuditStatus::Redundant;
  std::string reason;
};

struct SkillRecommendation {
  std::string slug;
  double score = 0;
  std::string reason;
};

struct LearnRecommendResult {
  bool success = false;
  std::string project_summary;
  std::vector<SkillAuditEntry> audit;
  std::vector<SkillRecommendation> recommendations;
  std::optional<std::string> gap_analysis;
  std::optional<std::string> error;
};

enum class SkillUpdateStatus { Updated, Unchanged, Failed };

struct SkillUpdateEntry {
  std::string name;
  SkillUpdateStatus status = SkillUpdateStatus::Unchanged;
};

struct LearnUpdateResult {
  bool success = false;
  long long updated = 0;
  long long unchanged = 0;
  std::vector<SkillUpdateEntry> results;
  std::optional<std::string> error;
};

enum class SkillGenerationScope { Project, User };

struct LearnGenerateParams {
  SkillGenerationScope scope = SkillGenerationScope::Project;
  std::string to_json() const;
};

struct LearnGenerateResult {
  bool success = false;
  std::optional<std::string> skill_name;
  std::optional<std::string> skill_path;
  std::optional<std::string> error;
};

enum class ToolRegistrySource { Builtin, Meta, Extension };
enum class ToolRegistryScope { User, Project };

struct ToolRegistryEntry {
  std::string name;
  std::string description;
  std::optional<bool> requires_approval;
  std::optional<std::string> approval_message;
  ToolRegistrySource source = ToolRegistrySource::Builtin;
  std::optional<ToolRegistryScope> scope;
  std::optional<bool> disabled;
  std::optional<std::string> created_at;
  std::optional<long long> schema_version;
  std::optional<std::string> handler_preview;
  std::optional<std::string> reuse_hint;
  std::optional<std::string> extension_id;
  std::optional<std::string> extension_version;
};

struct ToolRegistryDiagnostic {
  std::string file;
  std::string reason;
};

struct ToolsRegistryResult {
  std::vector<ToolRegistryEntry> tools;
  std::vector<ToolRegistryDiagnostic> diagnostics;
};

struct ContextCompactResult {
  bool enabled = false;
};

struct AutomodeIterationEvent {
  std::string session_id;
  long long iteration = 0;
  std::vector<std::string> actions;
  std::optional<long long> tokens_used;
  std::string timestamp;
};

struct AutomodeCompleteEvent {
  std::string session_id;
  long long iterations = 0;
  long long files_created = 0;
  long long files_modified = 0;
  std::string timestamp;
};

struct AutomodeErrorEvent {
  std::string session_id;
  std::string error;
  std::string timestamp;
};

struct PreToolHookEvent {
  std::string tool_id;
  std::string tool_name;
  std::string args_json;
  std::string timestamp;
};

struct PostToolHookEvent {
  std::string tool_id;
  std::string tool_name;
  bool success = false;
  double duration = 0;
  std::optional<std::string> output;
  std::string timestamp;
};

struct PrePromptHookEvent {
  std::string instruction;
  std::vector<std::string> mentioned_files;
  std::string timestamp;
};

enum class TokensUsageStatus { Actual, Unavailable };

struct PostResponseHookEvent {
  long long tokens_used = 0;
  std::optional<TokensUsageStatus> tokens_usage_status;
  long long tool_calls_count = 0;
  double duration = 0;
  std::string timestamp;
};

enum class HookFileChangeType { Create, Modify, Delete };

struct FileModifiedHookEvent {
  std::string file_path;
  HookFileChangeType change_type = HookFileChangeType::Modify;
  std::string tool_id;
  std::string timestamp;
};

struct SessionErrorHookEvent {
  std::string error;
  std::optional<std::string> code;
  std::optional<std::string> context_json;
  std::string timestamp;
};

struct StopHookEvent {
  long long tokens_used = 0;
  std::optional<TokensUsageStatus> tokens_usage_status;
  long long tool_calls_count = 0;
  double duration = 0;
  std::string timestamp;
};

enum class HookSessionType { Startup, Resume, Clear };

struct SessionStartHookEvent {
  HookSessionType session_type = HookSessionType::Startup;
  std::string timestamp;
};

enum class HookSessionEndReason { Quit, Clear, Exit, Error };

struct SessionEndHookEvent {
  HookSessionEndReason reason = HookSessionEndReason::Exit;
  double duration = 0;
  std::string timestamp;
};

struct SubagentStopHookEvent {
  std::string subagent_id;
  std::string subagent_name;
  std::string subagent_type;
  bool success = false;
  double duration = 0;
  std::optional<std::string> error;
  std::string timestamp;
};

struct PermissionRequestHookEvent {
  std::string tool;
  std::optional<std::string> path;
  std::optional<std::string> command;
  std::optional<std::string> args_json;
  std::string timestamp;
};

struct NotificationHookEvent {
  std::string notification_type;
  std::string message;
  std::string timestamp;
};

struct ContextCompactedHookEvent {
  long long cropped_count = 0;
  std::optional<std::string> summary;
  double usage_percent = 0;
  std::string reason;
  std::string timestamp;
};

struct ContextOverflowHookEvent {
  long long tokens_before = 0;
  long long tokens_after = 0;
  long long cropped_count = 0;
  double usage_percent = 0;
  std::string timestamp;
};

struct ContextWarningHookEvent {
  double usage_percent = 0;
  long long remaining_tokens = 0;
  std::string timestamp;
};

struct ContextCriticalHookEvent {
  double usage_percent = 0;
  long long remaining_tokens = 0;
  std::string timestamp;
};

struct McpInvocationRequestEvent {
  std::string request_id;
  std::string tool_name;
  std::string args_json;
  std::string timestamp;
};

struct McpToolsChangedEvent {
  std::vector<McpToolInfo> tools;
  std::string timestamp;
};

enum class LearningProgressStatus {
  Analyzing,
  LoadingRegistry,
  Evaluating,
  Generating,
  Updating
};

struct LearningProgressEvent {
  LearningProgressStatus status = LearningProgressStatus::Analyzing;
  std::string timestamp;
};

using SdkEventPayload =
    std::variant<
        std::monostate,
        AutomodeIterationEvent,
        AutomodeCompleteEvent,
        AutomodeErrorEvent,
        PreToolHookEvent,
        PostToolHookEvent,
        PrePromptHookEvent,
        PostResponseHookEvent,
        FileModifiedHookEvent,
        SessionErrorHookEvent,
        StopHookEvent,
        SessionStartHookEvent,
        SessionEndHookEvent,
        SubagentStopHookEvent,
        PermissionRequestHookEvent,
        NotificationHookEvent,
        ContextCompactedHookEvent,
        ContextOverflowHookEvent,
        ContextWarningHookEvent,
        ContextCriticalHookEvent,
        McpInvocationRequestEvent,
        McpToolsChangedEvent,
        LearningProgressEvent,
        StepEndEvent>;

struct SdkEvent {
  std::string type;
  std::string raw_json;
  SdkEventPayload payload;
  std::string method;

  std::string text_delta() const;
  std::string message_content() const;
  std::string tool_name() const;
  std::string request_id() const;
  std::string description() const;
  std::string autoresearch_phase() const;
  std::string autoresearch_operation() const;
};

struct RunResult {
  std::string id;
  std::string status;
  std::string text;
  std::vector<SdkEvent> events;
  std::vector<AgentStep> steps;
};

class AutohandSdk {
 public:
  explicit AutohandSdk(Config config = {});
  ~AutohandSdk();

  AutohandSdk(const AutohandSdk&) = delete;
  AutohandSdk& operator=(const AutohandSdk&) = delete;
  AutohandSdk(AutohandSdk&&) noexcept;
  AutohandSdk& operator=(AutohandSdk&&) noexcept;

  void start();
  void stop();
  bool is_started() const;

  std::string request(const std::string& method, const std::string& params_json = "{}");
  std::string prompt(const std::string& message, const PromptOptions& options = {});
  void stream_prompt(
      const std::string& message,
      const std::function<void(const SdkEvent&)>& on_event,
      const PromptOptions& options = {});
  std::string interrupt();
  std::string set_plan_mode(bool enabled);
  std::string set_permission_mode(const std::string& mode);
  std::string set_model(const std::string& model);
  std::string get_state();
  std::string get_messages();
  ResetResult reset();
  BrowserHandoffCreateResult create_browser_handoff(
      const BrowserHandoffCreateParams& params = {});
  BrowserHandoffAttachResult attach_browser_handoff(
      const BrowserHandoffAttachParams& params);
  BrowserHandoffAttachResult attach_latest_browser_handoff();
  AutomodeStartResult start_automode(const AutomodeStartParams& params);
  AutomodeStatusResult get_automode_status();
  AutomodeOperationResult pause_automode();
  AutomodeOperationResult resume_automode();
  AutomodeOperationResult cancel_automode(const AutomodeCancelParams& params = {});
  AutomodeGetLogResult get_automode_log(const AutomodeGetLogParams& params = {});
  GetSkillsRegistryResult get_skills_registry(const GetSkillsRegistryParams& params = {});
  InstallSkillResult install_skill(const InstallSkillParams& params);
  McpListServersResult list_mcp_servers();
  McpListToolsResult list_mcp_tools(const McpListToolsParams& params = {});
  McpGetServerConfigsResult get_mcp_server_configs();
  /// Calls the corresponding ordinary CLI runtime control.
  std::string set_browser_capabilities(int protocol_version, const std::string& extension_version, const std::vector<std::string>& tools);
  /// Calls the corresponding ordinary CLI runtime control.
  std::string set_max_thinking_tokens(std::optional<int> max_thinking_tokens);
  /// Calls the corresponding ordinary CLI runtime control.
  std::string get_supported_models();
  /// Calls the corresponding ordinary CLI runtime control.
  std::string get_context_usage();
  /// Calls the corresponding ordinary CLI runtime control.
  std::string reload_plugins();
  /// Calls the corresponding ordinary CLI runtime control.
  std::string get_account_info();
  /// Calls the corresponding ordinary CLI runtime control.
  std::string toggle_mcp_server(const std::string& server_name, bool enabled);
  /// Calls the corresponding ordinary CLI runtime control.
  std::string reconnect_mcp_server(const std::string& server_name);
  /// Calls the corresponding ordinary CLI runtime control.
  std::string set_mcp_servers(const std::string& servers_json);
  std::string get_supported_commands();
  std::vector<AgentInfo> get_supported_agents();
  bool supports_command(const std::string& command);
  void stream_command(
      const std::string& command,
      const std::string& args,
      const std::function<void(const SdkEvent&)>& on_event,
      const PromptOptions& options = {});
  std::string apply_flag_settings(const std::string& settings_json);
  std::string get_goal();
  std::string create_goal(const GoalParams& params);
  std::string update_goal(const GoalParams& params);
  std::string clear_goal();
  std::string queue_goal(const GoalParams& params);
  std::string start_queued_goal();
  std::string list_goal_templates();
  std::string start_autoresearch(const AutoresearchStartParams& params);
  std::string get_autoresearch_status();
  std::string stop_autoresearch();
  std::string get_autoresearch_history();
  std::string replay_autoresearch(const std::string& attempt_id, const std::string& evaluator = "original");
  std::string rescore_autoresearch(const std::string& attempt_id);
  std::string rescore_all_autoresearch();
  std::string compare_autoresearch(const std::string& left_attempt_id, const std::string& right_attempt_id);
  std::string get_autoresearch_pareto();
  std::string pin_autoresearch(const std::string& attempt_id, bool pinned);
  std::string prune_autoresearch(bool dry_run = true, bool yes = false);
  std::string permission_response(const std::string& request_id, const std::string& decision);
  PermissionAcknowledgedResult acknowledge_permission(const std::string& request_id);
  DirectoryAccessResponseResult respond_to_directory_access(
      const DirectoryAccessResponseParams& params);
  DirectoryAccessAcknowledgedResult acknowledge_directory_access(
      const std::string& request_id);
  ChangesDecisionResult decide_changes(const ChangesDecisionParams& params);
  SessionHistoryResult get_session_history(const SessionHistoryParams& params = {});
  SessionDetailsResult get_session(const std::string& session_id);
  SessionAttachResult attach_session(const SessionAttachParams& params);
  YoloSetResult set_yolo(const YoloSetParams& params);
  YoloSetResult set_yolo_compat(const YoloSetParams& params);
  SetVscodeMcpToolsResult set_vscode_mcp_tools(
      const SetVscodeMcpToolsParams& params);
  McpInvocationResponseResult respond_to_mcp_invocation(
      const McpInvocationResponseParams& params);
  LearnRecommendResult recommend_project_skills(
      const LearnRecommendParams& params = {});
  LearnUpdateResult update_project_skills();
  LearnGenerateResult generate_skill(const LearnGenerateParams& params);
  ToolsRegistryResult get_tools_registry();
  ContextCompactResult set_context_compact(bool enabled);

 private:
  friend class Run;
  std::string execute_prompt(const std::string& message,
      const std::function<void(const SdkEvent&)>& on_event,
      const PromptOptions& options, CancellationToken cancellation);
  class Impl;
  std::unique_ptr<Impl> impl_;
};

class Run {
 public:
  Run(AutohandSdk& sdk, std::string prompt, PromptOptions options = {});

  const std::string& id() const;
  void stream(const std::function<void(const SdkEvent&)>& on_event);
  RunResult wait();
  std::string json_text();
  void abort();

 private:
  AutohandSdk* sdk_;
  std::string id_;
  std::string prompt_;
  PromptOptions options_;
  class State;
  std::shared_ptr<State> state_;
};

class Agent {
 public:
  explicit Agent(Config config = {});

  Run send(std::string prompt, PromptOptions options = {});
  Run command(std::string command, std::string args = {}, PromptOptions options = {});
  Run deep_research(std::string topic, PromptOptions options = {});
  Run autoresearch(std::string objective, PromptOptions options = {});
  RunResult run(std::string prompt, PromptOptions options = {});
  std::string run_json(std::string prompt, std::string schema_json = "{}");
  void allow_permission(const std::string& request_id);
  void deny_permission(const std::string& request_id);
  void set_plan_mode(bool enabled);
  bool supports_command(const std::string& command);
  std::string get_goal();
  std::string create_goal(const GoalParams& params);
  std::string update_goal(const GoalParams& params);
  std::string clear_goal();
  std::string queue_goal(const GoalParams& params);
  std::string start_queued_goal();
  std::string list_goal_templates();
  std::string set_browser_capabilities(int protocol_version, const std::string& extension_version, const std::vector<std::string>& tools);
  std::string set_max_thinking_tokens(std::optional<int> max_thinking_tokens);
  std::string get_supported_models();
  std::string get_context_usage();
  std::string reload_plugins();
  std::string get_account_info();
  std::string toggle_mcp_server(const std::string& server_name, bool enabled);
  std::string reconnect_mcp_server(const std::string& server_name);
  std::string set_mcp_servers(const std::string& servers_json);
  ResetResult reset();
  BrowserHandoffCreateResult create_browser_handoff(
      const BrowserHandoffCreateParams& params = {});
  BrowserHandoffAttachResult attach_browser_handoff(
      const BrowserHandoffAttachParams& params);
  BrowserHandoffAttachResult attach_latest_browser_handoff();
  AutomodeStartResult start_automode(const AutomodeStartParams& params);
  AutomodeStatusResult get_automode_status();
  AutomodeOperationResult pause_automode();
  AutomodeOperationResult resume_automode();
  AutomodeOperationResult cancel_automode(const AutomodeCancelParams& params = {});
  AutomodeGetLogResult get_automode_log(const AutomodeGetLogParams& params = {});
  GetSkillsRegistryResult get_skills_registry(const GetSkillsRegistryParams& params = {});
  InstallSkillResult install_skill(const InstallSkillParams& params);
  McpListServersResult list_mcp_servers();
  McpListToolsResult list_mcp_tools(const McpListToolsParams& params = {});
  McpGetServerConfigsResult get_mcp_server_configs();
  std::string start_autoresearch(const AutoresearchStartParams& params);
  std::string get_autoresearch_status();
  std::string stop_autoresearch();
  std::string get_autoresearch_history();
  std::string replay_autoresearch(const std::string& attempt_id, const std::string& evaluator = "original");
  std::string rescore_autoresearch(const std::string& attempt_id);
  std::string rescore_all_autoresearch();
  std::string compare_autoresearch(const std::string& left_attempt_id, const std::string& right_attempt_id);
  std::string get_autoresearch_pareto();
  std::string pin_autoresearch(const std::string& attempt_id, bool pinned);
  std::string prune_autoresearch(bool dry_run = true, bool yes = false);
  void close();

 private:
  AutohandSdk sdk_;
};

std::string parse_json_text(const std::string& text);
std::string with_json_instruction(const std::string& prompt, const std::string& schema_json = "{}");
std::string json_escape(std::string_view value);
std::string format_slash_command(const std::string& command, const std::string& args = {});
std::string json_get_string(const std::string& json, const std::string& key);
std::string event_type_from_method(const std::string& method, const std::string& params_json);
SdkEvent sdk_event_from_notification(const std::string& method, const std::string& params_json);

}  // namespace autohand
