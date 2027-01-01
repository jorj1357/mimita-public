# Windows code-signing options

This document separates Windows executable code signing from MiMITA release
manifest signing. Stage 1 requires publisher signatures on release manifests
(ECDSA P-256/SHA-256, verified by the launcher). Windows Authenticode signing is
a separate trust and SmartScreen-reputation concern and is not required to
complete Stage 1 local implementation or tests. Azure is optional and is not a
Stage 1 dependency.

## Options

1. **No executable signature (current local state).**
   - Lowest setup cost.
   - Windows SmartScreen and antivirus products may warn about `mimita.exe`,
     `MimitaLauncher.exe`, and the game DLL.
   - Manifest signature still proves release integrity and publisher identity
     to the updater; it does not remove SmartScreen warnings.

2. **Organization Validation (OV) Authenticode certificate.**
   - Sign `MimitaLauncher.exe`, `mimita.exe`, and shipped DLLs with
     `signtool` using a certificate from a public CA.
   - SmartScreen reputation is built over time per certificate/publisher.
   - Private key must live in a hardware token or HSM-backed store, never in
     the repository or release archive.

3. **Extended Validation (EV) Authenticode certificate.**
   - SmartScreen reputation can still take time to develop.
   - Higher cost and hardware/cloud signing requirements.
   - Still a separate decision from manifest signing and release automation.

4. **Cloud signing service (for example Azure Trusted Signing or another
   managed signing provider).**
   - Centralizes key custody and audit logs.
   - Optional; evaluate cost, availability, and provider lock-in separately.
   - Must not be required to run local updater tests or publish test-signed
     mock releases.

## Recommended rollout

- Stage 1: implement and prove manifest signing with test keys; document the
  unsigned Windows warning and keep release artifacts reproducible.
- Before broad public Stable distribution: choose OV or EV Authenticode
  signing, provision the key in an approved hardware/cloud store, and sign the
  launcher, game executable, and shipped DLLs in the release pipeline.
- Keep manifest signing and Authenticode signing independent: rotating the
  manifest key must not invalidate Authenticode signatures, and losing an
  Authenticode certificate must not prevent the launcher from verifying an
  already-signed manifest.

## MiMITA Azure Artifact Signing setup

The production release path signs copies of `mimita.exe`, `game.dll`, and
`MimitaLauncher.exe` before calculating release hashes. Signing or verification
failure aborts publication. Local builds and mock publishing remain available
without Azure.

1. In the signing account, complete identity validation and create a Public Trust
   certificate profile. Identity validation requires the Identity Verifier role.
2. Assign the publisher identity the Artifact Signing Certificate Profile Signer
   role at the certificate profile scope. Use a dedicated identity for automation.
3. Install Microsoft's Artifact Signing Client Tools on the publisher host.
   Configure `MIMITA_WINDOWS_SIGNTOOL`, `MIMITA_ARTIFACT_SIGNING_DLIB`, and
   `MIMITA_ARTIFACT_SIGNING_METADATA` with absolute paths. Authenticate the
   publisher through a supported Azure credential. Keep credentials outside Git.
4. Set the metadata file's `Endpoint` to the account URI shown in Azure and set
   `CodeSigningAccountName` and `CertificateProfileName` to the actual names.
   The timestamp service is used so signatures remain verifiable after expiry.

See [Microsoft signing integration](https://learn.microsoft.com/en-us/azure/artifact-signing/how-to-signing-integrations)
and [role assignments](https://learn.microsoft.com/en-us/azure/artifact-signing/tutorial-assign-roles).
SmartScreen reputation still develops over time and warnings can remain.

## Verification checklist

- Signature verifies with `signtool verify /pa /all <file>` (or the chosen
  provider's equivalent).
- The signed file hashes still match the release manifest inventory.
- The launcher rejects a manifest whose archive or file hashes do not match,
  regardless of whether the executable has a valid Authenticode signature.
- Private keys and signing credentials are never present in the repository,
  client install, archive, logs, or evidence artifacts.
