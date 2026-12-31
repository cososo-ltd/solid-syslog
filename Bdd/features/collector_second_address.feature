@ipv6 @dual_stack
Feature: A device reaches a collector that does not answer at its first address
  A collector's name may have more than one address. Over TCP and TLS a
  device that cannot connect at the first address it is given for the name
  tries the next on its next send, so a collector that takes connections at
  only one of them still receives the device's records.

  The collector here is named, and takes connections only at the second
  address the device is given for that name.

  Scenario Outline: A record reaches a collector that answers only at its second address over <transport>
    Given the syslog oracle is running
    And the BDD target is running with default transport <transport>
    When the client names a collector that answers only at its second address
    And the client sends a message
    Then the syslog oracle receives 1 message at its second address over <transport>

    Examples:
      | transport |
      | tcp       |
      | tls       |
