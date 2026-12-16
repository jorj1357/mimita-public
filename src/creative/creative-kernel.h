// C01 creative kernel: one generalized operation pipeline for creative projects.
// Owner: creative operation service. Wraps existing world/video owners; owns
// canonical state/hash, revision/history, durable journal/snapshot, migration
// and author-scoped undo/redo. Does not own editor UI or network transport.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace MimitaCreative {

struct OperationRequest
{
    std::string schema_version = "2";
    std::string operation_id;
    std::string project_id;
    std::string branch_id = "main";
    std::string operation_type;
    std::string author;
    std::string client_id = "console";
    std::string session_id = "local";
    std::string requested_at_utc;
    std::uint64_t client_tick = 0;
    std::uint64_t base_revision = 0;
    std::string target_object_id;
    std::string target_property;
    std::string args_json = "{}";
    std::vector<std::string> causal_dependencies;
    std::string interface_name = "console";
};

struct OperationResult
{
    bool accepted = false;
    bool rejected = false;
    bool conflict = false;
    bool restored = false;
    std::string operation_id;
    std::string project_id;
    std::string branch_id;
    std::string operation_type;
    std::string stage;
    std::string reason_code;
    std::string reason;
    std::uint64_t revision = 0;
    std::uint64_t server_seq = 0;
    std::uint64_t current_revision = 0;
    std::string content_hash;
    std::string normalized_hash;
    std::uint64_t tick = 0;
    std::string accepted_at_utc;
    std::string result_json = "{}";
};

struct ProjectQuery
{
    bool found = false;
    std::string error;
    std::string project_id;
    std::string kind;
    std::string branch_id;
    std::string owner_principal;
    int schema_version = 2;
    std::uint64_t revision = 0;
    std::uint64_t server_seq = 0;
    std::string content_hash;
    std::string state_json;
    std::string history_json;
    std::string info_json;
};

class KernelImpl;

class CreativeKernel
{
public:
    CreativeKernel();
    ~CreativeKernel();
    CreativeKernel(CreativeKernel&&) noexcept;
    CreativeKernel& operator=(CreativeKernel&&) noexcept;
    CreativeKernel(const CreativeKernel&) = delete;
    CreativeKernel& operator=(const CreativeKernel&) = delete;

    static CreativeKernel& instance();

    enum FaultFlag : std::uint32_t
    {
        FaultNone = 0,
        FaultSkipDuplicateCheck = 1u << 0,
        FaultSkipPersistence = 1u << 1,
        FaultBypassAuthorization = 1u << 2,
        FaultAllowStaleBase = 1u << 3,
        FaultPartialTransaction = 1u << 4,
        FaultCrossAuthorUndo = 1u << 5,
        FaultIncludeViewInHash = 1u << 6,
        FaultForkMutatesParent = 1u << 7,
    };

    void setRoot(const std::string& root);
    std::string root() const;
    void setFaultFlags(std::uint32_t flags);
    std::uint32_t faultFlags() const;
    void clearCache();

    OperationResult createProject(const std::string& projectId,
                                  const std::string& kind,
                                  const std::string& owner,
                                  const std::string& name = "",
                                  const std::string& client = "console",
                                  const std::string& session = "local",
                                  const std::string& interfaceName = "console");
    OperationResult openProject(const std::string& projectId,
                                const std::string& branchId = "main",
                                const std::string& client = "console",
                                const std::string& session = "local",
                                const std::string& interfaceName = "console");
    OperationResult submit(const OperationRequest& request);
    OperationResult undo(const std::string& projectId,
                         const std::string& author,
                         const std::string& branchId = "main",
                         const std::string& targetOperationId = "",
                         const std::string& client = "console",
                         const std::string& session = "local",
                         std::uint64_t tick = 0);
    OperationResult redo(const std::string& projectId,
                         const std::string& author,
                         const std::string& branchId = "main",
                         const std::string& targetOperationId = "",
                         const std::string& client = "console",
                         const std::string& session = "local",
                         std::uint64_t tick = 0);
    OperationResult forkProject(const std::string& sourceProjectId,
                                const std::string& newProjectId,
                                const std::string& author,
                                const std::string& sourceBranch = "main",
                                const std::string& targetBranch = "main",
                                const std::string& client = "console",
                                const std::string& session = "local",
                                std::uint64_t baseRevision = 0);
    OperationResult migrateProject(const std::string& projectId,
                                   int targetSchemaVersion,
                                   const std::string& actor = "local",
                                   std::uint64_t tick = 0);

    bool grantCapability(const std::string& projectId,
                         const std::string& principal,
                         const std::string& capability,
                         std::string& error);
    bool setView(const std::string& projectId,
                 const std::string& sessionId,
                 const std::string& key,
                 const std::string& valueJson);
    std::string getView(const std::string& projectId,
                        const std::string& sessionId,
                        const std::string& key) const;

    ProjectQuery queryProject(const std::string& projectId,
                              const std::string& branchId = "main",
                              bool includeHistory = false) const;
    std::vector<std::string> listProjects() const;
    bool projectExists(const std::string& projectId) const;

    // Schema conversion helpers exposed for round-trip tests and journal load.
    static bool migrateProjectSnapshotJson(const std::string& snapshotJson,
                                           int fromVersion,
                                           int toVersion,
                                           std::string& outJson,
                                           std::string& error);
    static bool migrateOperationJson(const std::string& operationJson,
                                     int fromVersion,
                                     int toVersion,
                                     std::string& outJson,
                                     std::string& error);
    static std::string canonicalJson(const std::string& jsonText,
                                     std::string* error = nullptr);

    struct SelfTestResult
    {
        bool passed = false;
        int checks = 0;
        int failed = 0;
        int mutationsDetected = 0;
        std::vector<std::string> failures;
        std::string report;
    };
    SelfTestResult runSelfTest();

private:
    std::unique_ptr<KernelImpl> mImpl;
};

std::string utcNow();
void registerCreativeCommands();
const char* versionString();

} // namespace MimitaCreative
