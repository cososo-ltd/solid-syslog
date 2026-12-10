@isolated_caller
Feature: An isolated caller logs through the device's logger
  Code the kernel keeps apart from the logger cannot reach the logger's
  memory, so it asks for a record through a channel. The logger makes the
  record: the caller's identity and message, the device's HOSTNAME, and the
  logger's own structured data, in the one sequence every record of the
  device shares. A request the kernel refuses costs the caller and nothing
  else.

  Scenario: A record from an isolated caller carries its identity and the device's
    Given the syslog oracle is running
    And the BDD target is running with transport udp
    When an isolated caller sends a syslog message
    Then the syslog oracle receives 1 message
    And the app name is "IsolatedCaller"
    And the process ID is "caller-1"
    And the syslog oracle receives a message with the system hostname
    And the structured data contains software "SolidSyslogBddTarget"

  Scenario: An isolated caller's own structured data follows the logger's
    Given the syslog oracle is running
    And the BDD target is running with transport udp
    When an isolated caller sends a syslog message with structured data of its own
    Then the syslog oracle receives 1 message
    And the structured data contains detail "From the isolated caller"
    And the structured data ends with the element "caller@32473"

  Scenario: An isolated caller's records share the device's sequence
    Given the syslog oracle is running
    And the BDD target is running with transport udp
    When the client sends a message
    And an isolated caller sends a syslog message
    And the client sends a message
    Then the syslog oracle receives 3 messages
    And the syslog oracle receives 3 messages with sequential sequenceId values

  Scenario: A request for memory the caller cannot read costs only the caller
    Given the syslog oracle is running
    And the BDD target is running with transport udp
    When an isolated caller asks for a record of memory it cannot read
    Then the kernel ended the isolated caller
    When the client sends a message
    Then the syslog oracle receives 1 message
    And the app name is "SolidSyslogBddTarget"
    And the structured data contains sequenceId "1"
