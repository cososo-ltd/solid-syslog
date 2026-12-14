@tcp
Feature: TCP message delivery
  An example wired with a real (non-Null) buffer sends messages via
  TCP transport with RFC 6587 octet-counting framing. Linux runner
  uses the pthread-driven Threaded example; Windows runner uses the
  Win32-thread-driven example (S13.18). The same scenario pins both
  wirings against their respective oracle (syslog-ng / OTel collector).

  @kconfig_logger
  Scenario: Message delivered over TCP
    Given the syslog oracle is running
    When the BDD target sends a syslog message with transport tcp
    Then the syslog oracle receives a message with priority "134"
