@kconfig_logger @collector_unknown
Feature: The collector is named while the device runs
  A logger that does not know its collector holds its records, and sends
  them once the application names one.

  Scenario: A record waits until the collector is named
    Given the syslog oracle is running
    And the BDD target is running with default transport udp
    When the client forgets the collector
    And the client sends a message
    Then the syslog oracle receives no more messages
    When the client names the collector "syslog-ng"
    Then the syslog oracle receives 1 message over udp
