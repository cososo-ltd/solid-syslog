@tcp @buffered @store
Feature: Capacity threshold alert
  An early-warning callback fires when the block store crosses a configured
  capacity threshold, before the terminal full-store callback engages.
  The callback marker is observed via a host file on POSIX/Windows
  (OnThresholdCrossed writes /tmp/solidsyslog_threshold_marker.log) and
  via a [THRESHOLD-CROSSED] line on the UART of a board image (which the
  behave harness's captured-stdout reader sees) — see
  Bdd/features/steps/syslog_steps.py::_threshold_marker_present for the
  cross-target assertion.

  Scenario: Threshold callback fires when usage crosses configured threshold
    Given the syslog oracle is running
    And the block store is enabled with max-blocks 2 and max-block-size 520 and discard-policy oldest
    And the capacity threshold callback is enabled at 200 bytes
    And the BDD target is running with transport tcp and no structured data
    When the syslog oracle stops accepting TCP connections
    And the client sends 4 messages
    Then the capacity threshold callback was invoked

  Scenario: Threshold callback does not fire while usage stays below threshold
    Given the syslog oracle is running
    And the block store is enabled with max-blocks 2 and max-block-size 520 and discard-policy oldest
    And the capacity threshold callback is enabled at 5000 bytes
    And the BDD target is running with transport tcp and no structured data
    When the client sends a message
    Then the syslog oracle receives 1 message
    And the capacity threshold callback was not invoked
