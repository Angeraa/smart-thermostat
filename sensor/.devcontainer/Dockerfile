FROM espressif/idf:latest

ENV LC_ALL=C.UTF-8
ENV LANG=C.UTF-8

RUN echo "source /opt/esp/idf/export.sh > /dev/null 2>&1" >> ~/.bashrc

ENTRYPOINT [ "/opt/esp/entrypoint.sh" ]
CMD ["/bin/bash", "-c"]