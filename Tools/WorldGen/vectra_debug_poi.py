import unreal
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
cls = unreal.load_class(None, "/Script/Vectra.VectraPOIMarker")
for a in actors.get_all_level_actors():
    if a.get_class() == cls and "Caldera" in a.get_actor_label():
        ism = a.get_component_by_class(unreal.InstancedStaticMeshComponent)
        unreal.log("[VectraDbg] actor loc %s" % a.get_actor_location())
        unreal.log("[VectraDbg] ism world loc %s scale %s mobility %s" % (ism.get_world_location(), ism.get_world_scale(), ism.mobility))
        n = ism.get_instance_count()
        unreal.log("[VectraDbg] instances %d" % n)
        for i in range(min(n, 4)):
            t = ism.get_instance_transform(i, True)
            unreal.log("[VectraDbg]  %d world %s scale %s" % (i, t.translation, t.scale3d))
        mesh = ism.static_mesh
        b = mesh.get_bounds()
        unreal.log("[VectraDbg] mesh bounds origin %s extent %s" % (b.origin, b.box_extent))
