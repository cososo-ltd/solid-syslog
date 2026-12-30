@ipv6
Feature: A device on an IPv6 network reaches its collector
  A device wired to reach a destination of either family sends its records
  to a collector that has only an IPv6 address, over each transport, and
  can be moved between a collector on an IPv4 network and one on an IPv6
  network while it runs.

  The collector's IPv6 listeners are on ports of their own, and each record
  they take is kept with the address it came from. The port says which
  listener took the record; the address says it crossed an IPv6 network.

  Where the collector's name has an address in both families the device
  uses the IPv4 one. Every other feature shows that when it runs in this
  lane: the name they send to has both, and the listeners they read are
  IPv4 alone.

  Scenario Outline: A record reaches a collector named by its IPv6 address over <transport>
    Given the syslog oracle is running
    And the BDD target is running with default transport <transport>
    When the client names the collector by its IPv6 address
    And the client sends a message
    Then the syslog oracle receives 1 message over <transport>_ipv6
    And the message over <transport>_ipv6 came from an IPv6 address

    Examples:
      | transport |
      | udp       |
      | tcp       |
      | tls       |

  @dual_stack
  Scenario: A device moves between an IPv4 and an IPv6 collector while it runs
    Given the syslog oracle is running
    And the BDD target is running with default transport udp
    When the client sends a message
    Then the syslog oracle receives 1 message over udp
    When the client names the collector by its IPv6 address
    And the client sends a message
    Then the syslog oracle receives 1 message over udp_ipv6
    And the message over udp_ipv6 came from an IPv6 address
    When the client names the collector by its IPv4 address
    And the client sends a message
    Then the syslog oracle receives 2 messages over udp
    And the syslog oracle receives 1 message over udp_ipv6

  @requires_message_size_1500 @windows_wip
  Scenario: Oversize UTF-8 message over IPv6 is clipped at a codepoint boundary
    Given the syslog oracle is running
    And the client's message body is an oversize UTF-8 message
    And the BDD target is running with default transport udp
    When the client names the collector by its IPv6 address
    And the client sends a message
    Then the syslog oracle receives 1 message over udp_ipv6
    And the message over udp_ipv6 came from an IPv6 address
    And the received message is shorter than the sent message
    And the received message is a clean prefix of the sent message
