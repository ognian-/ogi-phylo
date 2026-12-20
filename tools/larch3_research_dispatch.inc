    if(command=="optimal-topologies" || command=="verify-topologies" ||
       command=="count-topologies" || command=="verify-count")
      return larch3::topology_family_cli(argc,argv,output,diagnostics);
    if(command=="refit")return larch3::certificate_refit_cli(argc,argv,output,diagnostics);
    if(command=="verify" && argc>2 && string_view{argv[2]}=="--joint")
      return larch3::joint_certificate_cli(argc,argv,output,diagnostics);
