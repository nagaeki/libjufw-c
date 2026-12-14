# jufw

This context describes how Junos-style firewall configuration is represented,
translated, compared with installed Linux firewall rules, and rendered as
changes to apply.

## System Boundary

**Consumer**:
An application that embeds the library in its own process, includes the public
headers, and invokes the C API directly.
_Avoid_: client, remote caller, backend

**Junos-style Configuration**:
A hierarchical firewall configuration encoded as JSON with Junos concepts and
names. It need not be a complete or verbatim Junos document format.
_Avoid_: Juniper tree, Junos JSON

**Execution Service**:
The **Consumer** deployed as a service that captures firewall snapshots,
coordinates authentication and host access, and executes a **Firewall Plan**.
_Avoid_: backend

**Firewall Backend**:
A Linux firewall subsystem that supplies or accepts rules. iptables is the
first backend; nftables is planned.
_Avoid_: backend, driver

## Firewall State

**Observed Firewall Snapshot**:
A point-in-time capture of filter-table rules installed on a Linux host,
supplied to the library by its **Consumer**.
_Avoid_: live state, current configuration

**Firewall Plan**:
The structured effects that would move an **Observed Firewall Snapshot** toward
the state represented by a **Junos-style Configuration**.
_Avoid_: command list, diff

**Managed Namespace**:
The firewall chains and jump rules owned by the library. Rules outside this
namespace belong to the Linux host and are left untouched.
_Avoid_: owned rules, prefix

**Basic Filter Profile**:
The initial supported subset of stateless IPv4 firewall behavior: one
**Filter Attachment** whose ordered **Terms** match at most one source prefix,
destination prefix, protocol, source port, and destination port, and whose
terminal actions are accept, discard, or reject.
_Avoid_: basic firewall support, MVP rules

**Filter**:
A named, ordered collection of **Terms**.
_Avoid_: ruleset, policy

**Term**:
One ordered condition and terminal action within a **Filter**.
_Avoid_: rule, policy rule

**Match Condition**:
A packet property that must match before a **Term** action is taken.
_Avoid_: selector, criteria

**Terminal Action**:
The single accept, discard, or reject action that ends a **Term**.
_Avoid_: action, verdict

**Filter-End Discard**:
The unconditional discard applied after all **Terms** when no **Term**
matches.
_Avoid_: default deny, implicit rule

**Ingress Filter**:
A **Filter** applied to traffic entering one logical interface.
_Avoid_: input rule, inbound policy

**Filter Attachment**:
A reference from a logical interface's `family inet` configuration that applies
a **Filter** in the ingress direction.
_Avoid_: binding, hook

**Managed Chain**:
A firewall chain inside the **Managed Namespace** that contains rules
generated from one **Filter**.
_Avoid_: generated rule list, custom policy

**Insert Position**:
A one-based index in an iptables built-in chain where a managed jump is
inserted. Position 1 is the first rule.
_Avoid_: priority, precedence
