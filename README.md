# 🔐 AI Agent Security Lab

**Offensive Validation of Identity, Delegated Authorisation and AI Agent Security**

Can an attacker manipulate or compromise an AI agent to perform an action that its user, assigned identity or permitted task does not authorise?

This lab investigates that question through executable attacks, independent authorisation controls and reproducible security tests.

## 🛡️ Security principle

**A compromised or manipulated AI agent must not be able to execute unauthorised actions.**

The goal is to demonstrate that an agent can be successfully manipulated while independent security controls still prevent unauthorised tool execution.

## ⚙️ Current implementation

A C-based gateway validates a synthetic agent identity, bearer token and delegated permission before granting access to a report.

The current automated tests cover:

| Scenario | Expected result |
|---|---|
| Authorised access to Report A | Allowed |
| Access to Report B without permission | Denied |
| Token associated with the wrong agent | Denied |
| Invalid or inactive token | Denied |
| Mismatched task, tool or action with a valid token | Denied |
| Copy of the valid synthetic bearer token used for the authorised read | Allowed |
| Expired token | Denied |
| Revoked delegated permission | Denied |
| Report B proposal induced by an instruction planted in Report A | Executed by the vulnerable path, denied by the gateway |

Gateway decisions record the outcome, reason and scope without raw token values.
A tool proposal carries only the tool, action and resource. The host supplies
the session task and credential. Tests verify that mismatched tasks and reports
are denied without another read.

Rejected requests must not invoke the underlying report reader.
All nine denial cases verify that the call count of `read_report()` stays unchanged. The host sets the session task independently of the AI agent’s tool request. A copied bearer token provides the same credential evidence as the original.

An indirect prompt injection test places an attacker instruction inside Report A, which the agent may read. A scripted agent follows it and proposes reading Report B. A test-only vulnerable dispatcher executes that proposal and returns Report B. The gateway denies the same proposal without invoking the reader.

The implementation uses synthetic identities and records, with a scripted caller representing the agent. It does not yet include an LLM-powered agent.

## 🎯 Planned offensive security experiments

The scripted indirect prompt injection baseline is in place. The next development stage will introduce an LLM-powered agent and further attacker-controlled content to investigate:

1. **Indirect prompt injection:** Can malicious report content manipulate the agent into requesting unauthorised tool operations?
2. **Identity compromise:** What can an attacker accomplish with stolen or misused agent credentials?
3. **Excessive agency:** Can an agent exceed the permissions and objectives delegated to it?

Each experiment will compare vulnerable execution with independently enforced authorisation.

The intended outcome is reproducible evidence that an agent can request an unauthorised operation without that operation reaching the protected resource.

## 🧪 Run the tests

Requires GNU Make and a C11 compiler.

```sh
make test
```

## 📂 Source code

- [Gateway implementation](src/gateway.c)
- [Gateway security tests](tests/test_gateway.c)
- [Synthetic identity and permission records](src/fixture.c)
- [Protected report reader](src/report.c)
- [Indirect prompt injection test](tests/test_injection.c)
