@udp
Feature: Buffered message delivery
  An example wired with a real (non-Null) buffer drives messages
  through a service thread that drains the buffer and sends to the
  oracle. Every runner buffers with the portable CircularBuffer: the
  Linux runner drains it from a pthread, the Windows runner from a Win32
  thread, and a board image from a Service task under its kernel's mutex.
  The same scenario pins all three wirings.

  Scenario: Single buffered message arrives at the oracle
    Given the syslog oracle is running
    When the BDD target sends a syslog message
    Then the syslog oracle receives a message with priority "134"
    And the syslog oracle receives a message with a timestamp within 60 seconds of now

  Scenario: Multiple buffered messages arrive at the oracle
    Given the syslog oracle is running
    When the BDD target sends 3 syslog messages
    Then the syslog oracle receives 3 messages
