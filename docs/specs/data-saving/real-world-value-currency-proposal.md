// 2026-11-29
/* purpose
* propose a future MiMITA currency that could move across modes or have outside value
* make issuer, ledger, redemption, custody, privacy, and attack assumptions reviewable
* this file DOES NOT approve issuance, transfers, redemption, sales, or real-money use
* this file DOES NOT claim legal compliance, security, or century-scale availability
*/

# Proposal: MiMITA cross-mode and real-world-value currency

**Status:** Research proposal only; no product or implementation approval.

## Audience and authority

This proposal is for public product, security, operations, financial, and jurisdiction-specific legal review. The existing [distribution specification](../distribution/distribution.md) explicitly states that cryptocurrency, tradable hosting rewards, and real-world-value tokens are not approved and require a separate public decision. This document satisfies the request to describe the desired system; it does not change that approval state.

No agent may infer authority to issue a token, accept money, promise redemption, sell goods, operate a wallet service, or represent that MiMITA currency is money. A separate explicit public decision is required before any value-bearing implementation or pilot. This document is not legal or financial advice.

## Desired outcome

A player may hold durable MiMITA value and use it in any participating MiMITA mode. The larger aspiration is that the player may transfer it for USD or use it to buy real-world goods. A player who returns many years later can recover the same records only if copies, keys, readable formats, and accountable operators survive; software alone cannot guarantee that every copy and recovery secret exists in 3036.

The proposal separates three products that must not be silently conflated:

1. **Closed-loop cross-mode points:** usable only for game features and non-redeemable outside MiMITA.
2. **Transferable digital value:** user-to-user transfer or exchange, with fraud, custody, and double-spend rules.
3. **Redeemable value:** issuer or merchant converts balances to USD or physical goods, creating operational and jurisdiction-specific obligations that depend on the exact model.

A decision may approve one tier while rejecting or deferring the others.

## Model

- **Issuer:** the entity or governance body allowed to create and destroy units.
- **Holder:** a person controlling a credential or recovery method associated with a balance.
- **Ledger:** the ordered record of issuance, transfers, redemptions, reversals, and disputes.
- **Custody:** who can authorize a transaction and who can recover or freeze an account.
- **Redeemer:** the entity that pays USD or supplies a good for a presented unit.
- **Replica:** an independently held copy of encrypted or public ledger data.
- **Finality:** the point after which an accepted transfer cannot be rolled back, except through an explicit dispute/reversal operation.

An open-source implementation MUST rely on reviewed public cryptography and explicit trust assumptions, never hidden source code or embedded universal secrets. A signature establishes control of a key; it does not establish that gameplay was fair or that a reward was earned.

## Invariants for any future approved design

- No real-world value is promised until the issuer, redeeming party, applicable jurisdictions, reserves/funding, fees, dispute policy, and service continuity are identified.
- Every unit has an auditable issuance source and a defined supply rule.
- No transfer or redemption may spend the same units twice under the chosen ledger model.
- The system MUST specify what happens during partitions, server outages, lost keys, compromised accounts, mistaken transfers, chargebacks, insolvency, and operator closure.
- Private identity data, authentication credentials, recovery secrets, and private purchase history MUST NOT be published on an immutable public ledger.
- A local file, checksum, client signature, or open-source code MUST NOT be presented as proof that a real-world claim is valid.
- No gameplay client may mint globally redeemable value solely by submitting a local save or kill claim.
- Any pilot MUST have a clear opt-in, exit, export, and refund/recovery policy consistent with the approved model.
- System access, account closure, transaction review, and sanctions/fraud controls MUST be defined before transfers or redemption are enabled.
- Data retention and cryptographic migration MUST support safe upgrade, export, key rotation, and recovery without implying that data survives without any remaining copy or steward.

## Candidate trust models

### Central issuer, public audit trail

A named issuer controls issuance and a replicated ledger records signed transactions. This can offer a clear dispute and recovery owner, but creates issuer custody, availability, reserve, governance, and shutdown risk. A public audit trail can leak transaction relationships even without names.

### User-custodied keys with a quorum or federation

Users hold signing keys and independent operators validate or replicate transactions. This reduces reliance on one service, but requires a consensus/finality model, operator incentives, Sybil resistance, upgrade governance, lost-key recovery, and abuse handling. A key-only bearer model can permanently strand value when a key is lost.

### Local-only game record

A device stores editable or signed local records. This is suitable for offline/modded play but cannot provide reliable scarcity or redemption against a hostile owner-controlled device. It is not an acceptable source of real-world value without a separate trusted validation layer.

No candidate is selected by this proposal.

## Threat and failure review

The future review MUST model open-source code under active attack, malicious clients, compromised hosts, duplicate/replayed transactions, conflicting offline spends, stolen or lost keys, save rollback, fake gameplay rewards, fraudulent redemption, account recovery abuse, operator collusion, denial of service, software supply-chain compromise, transaction graph surveillance, coercion, insider misuse, and unavailable or insolvent operators.

Cryptographic integrity is only one control. A valid signature cannot determine whether a goblin was legitimately killed, a physical product was shipped, a purchaser reversed a bank transfer, or a human account holder is entitled to recovery. Those decisions need trusted evidence and accountable policies.

## Privacy and sensitive data

The system MUST keep identity verification and recovery data out of public game content and public ledger fields. If encrypted backups are used, client-side encryption must be evaluated alongside key loss, recovery, metadata leakage, malicious recipients, and format migration. Encryption protects bytes from readers who lack the key; it does not prove balance correctness or keep the only ciphertext replica online.

## 1000-year durability aspiration

A long-horizon design needs user-controlled exports, multiple independently operated copies, documented open formats, hash/signature algorithms with migration paths, periodic restore exercises, key recovery choices, and a named stewardship plan. Replication must not mean publishing sensitive plaintext. If every copy is destroyed or every decryption key is lost, the record cannot be reconstructed from an account name. No design may promise 3036 recovery without explicit surviving-copy and stewardship assumptions.

## Decisions required before implementation

1. Is the product closed-loop game value, transferable property, redeemable balance, or a staged combination?
2. Who is the issuer, and who bears the obligation to honor redemption?
3. Is there a fixed supply, discretionary issuance, gameplay issuance, purchase issuance, or a combination?
4. Which modes/worlds accept the currency, and can creators create their own separate currencies?
5. Are user-to-user transfers allowed? Are balances custodial, self-custodied, or federated?
6. How are conflicting offline transactions and double spends resolved?
7. What happens for refunds, chargebacks, fraud, mistaken sends, death/incapacity, account bans, and lost recovery material?
8. Who pays operating, audit, customer support, security response, tax, and product fulfillment costs?
9. Which countries or states are in scope, and which activities are reviewed by qualified counsel before launch?
10. What personal data is collected, how long is it kept, and how can a user export or delete it where permitted?
11. What happens if MiMITA, the issuer, an operator, a merchant, or the community governance process ends?
12. What evidence and independent security audit are required before any pilot?

## Events and operations if later approved

A later approved specification must define versioned events for issuance, transfer request, acceptance/finality, redemption, refund/reversal, dispute, key rotation, account recovery, and ledger checkpoint. It must define public vs private fields, idempotency keys, audit access, rate limits, retention, incident response, and user-visible pending/final/reversed status.

## Performance and resource rules

A value system MUST NOT run ledger validation or durable writes on the 60 Hz simulation thread. If later approved, transaction ordering and persistence operate asynchronously with bounded queues, idempotent retries, explicit backpressure, and measured end-to-end finality. A future system must publish transaction throughput, finality latency, outage recovery, replication count, and storage costs under a specified workload before expanding scope.

## Migration and review gates

1. Publicly review this proposal and choose whether any tier should proceed.
2. Obtain qualified review for each jurisdiction and activity before accepting money, issuing redeemable value, transferring value, or fulfilling goods.
3. Produce a threat model and independently review the selected ledger, custody, key recovery, privacy, and dispute model.
4. Define governance, issuer continuity, reserves/funding, accounting, customer support, incident response, and shutdown procedures.
5. Specify a non-redeemable test environment that cannot be mistaken for production value.
6. Approve a narrowly scoped pilot separately, with explicit users, limits, duration, rollback, and evidence.
7. Expand only after independent audit and measured operation.

## Acceptance for this proposal

- Reviewers can distinguish closed-loop points, transferable value, and real-world redemption without ambiguity.
- Issuer, ledger, redemption, custody, privacy, fraud, availability, recovery, governance, and shutdown questions are explicit and unresolved until approved.
- The distribution specification remains the authority on product approval; this proposal does not enable or imply issuance.
- No implementation, token, wallet, transfer, purchase, redemption, or legal-compliance claim is introduced by this proposal.

## Non-goals

This document does not choose a blockchain, token, bank, payment processor, custodian, issuer, exchange rate, reserve, merchant, jurisdiction, legal classification, or launch plan. It does not authorize deposits, withdrawals, real-money sales, real-world purchases, or redemption.

## External review references

- U.S. Financial Crimes Enforcement Network, [Application of FinCEN's Regulations to Certain Business Models Involving Convertible Virtual Currencies (2019)](https://www.fincen.gov/resources/statutes-regulations/guidance/application-fincens-regulations-certain-business-models).
- U.S. Financial Crimes Enforcement Network, [Am I an MSB?](https://www.fincen.gov/am-i-msb/).

These references are issue-spotting material only. Whether any requirement applies depends on the activity and jurisdiction and must be reviewed by qualified counsel before an approved pilot.
