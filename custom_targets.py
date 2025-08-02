#!/usr/bin/env python

Import("env")

env.AddCustomTarget(
    name="uploadchoice",
    dependencies=None,
    actions=[
        "python upload_chooser.py"
    ],
    title="Upload con selettore ESP",
    description="Carica il firmware con selezione interattiva della scheda"
) 