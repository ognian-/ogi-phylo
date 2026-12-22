    if(command=="retain-splits")return larch3::larch3_retain_splits(argc,argv,output,diagnostics);
    if(command=="optimal-topologies" || command=="verify-topologies" ||
       command=="count-topologies" || command=="verify-count" ||
       command=="plan-topologies" || command=="verify-plan" ||
       command=="symbolic-topologies" || command=="verify-symbolic" ||
       command=="query-topologies" || command=="verify-query" ||
       command=="factor-grammar" || command=="verify-factor" ||
       command=="query-grammar" || command=="verify-grammar")
      return larch3::topology_family_cli(argc,argv,output,diagnostics);
    if(command=="refit")return larch3::certificate_refit_cli(argc,argv,output,diagnostics);
    if(command=="verify" && argc>2 && string_view{argv[2]}=="--joint")
      return larch3::joint_certificate_cli(argc,argv,output,diagnostics);
