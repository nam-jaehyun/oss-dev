FROM debian:bookworm-slim AS gitserver
RUN apt-get update && apt-get install -y --no-install-recommends git
ENTRYPOINT ["git", "daemon", "--reuseaddr", "--base-path=/repos", "--export-all", "--disable=receive-pack", "--strict-paths", "/repos/kvd.git"]

FROM jenkins/jenkins:lts-jdk21 AS controller
USER root
RUN apt-get update && apt-get install -y --no-install-recommends python3 python3-venv git unzip
USER jenkins
RUN jenkins-plugin-cli --plugins workflow-aggregator git junit sonar credentials-binding
