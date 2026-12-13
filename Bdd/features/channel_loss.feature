@channel_loss
Feature: Requests lost before they reach the logger are reported
  A caller's request crosses to the logger's process without waiting, so one
  the channel cannot take is lost. It never reaches the logger, takes no
  sequenceId, and leaves no gap at the collector. The caller's side counts
  the losses, and the count arrives with its next request, where the logger's
  process reports it.

  Scenario: Requests a full channel loses are reported with their count
    Given the syslog oracle is running
    And the BDD target is running with transport udp
    When an isolated caller logs faster than the logger takes its requests
    Then the target reports that requests were lost on their way to the logger
    And every request the caller made is received or counted as lost
