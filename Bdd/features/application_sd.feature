@kconfig_logger @application_sd
Feature: Structured data the application adds to every record
  An application whose logger the pack creates from Kconfig says there how
  many SD-ELEMENTs of its own every record carries, and the logger asks for
  each as it is created. A record logged with structured data of its own
  carries both.

  Scenario: Every record carries the application's own structured data
    Given the syslog oracle is running
    When the BDD target sends a syslog message
    Then the structured data contains site "Test bench"

  Scenario: A record's own structured data travels with the application's
    Given the syslog oracle is running
    When the BDD target sends a custom syslog message
    Then the structured data contains site "Test bench"
    And the structured data contains detail "Hello World"
