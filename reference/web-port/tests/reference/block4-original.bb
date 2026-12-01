Function UpdateEnemies() 
	For enemy.ENEMIES = Each ENEMIES
		
		enemy\oldX = EntityX(enemy\collider)
		enemy\oldZ = EntityZ(enemy\collider)
		
		enemy\steptimer# = enemy\steptimer# + enemy\speed
		PositionEntity enemy\soundemitter, EntityX(enemy\collider),EntityY(enemy\collider),EntityZ(enemy\collider)
		
		If enemy\steptimer# >= 0.7 And KillTimer = 0 Then
			enemy\steptimer# = enemy\steptimer# - 0.7
			EmitSound MonsterStepSFX(Rand(0,3)),enemy\soundemitter
		EndIf
		
		PositionEntity enemy\obj, EntityX(enemy\collider), EntityY(enemy\collider) - 0.4, EntityZ(enemy\collider)	
		RotateEntity enemy\obj, 0, EntityYaw(enemy\collider), EntityRoll(enemy\collider)
		
		MoveEntity(enemy\collider, 0,1,0)
		MoveEntity(collider, 0,1,0)
		
		;If EntityVisible(enemy\collider, camera) Then
			If enemy\dorotation Then PointEntity enemy\collider, camera
			RotateEntity enemy\collider, 0, EntityYaw(enemy\collider), EntityRoll(enemy\collider)
			MoveEntity enemy\collider, 0, 0, enemy\speed
			If Distance2(EntityX(enemy\collider), EntityY(enemy\collider), EntityZ(enemy\collider)) > 0.8 Then 
				If DO_ANIMATION=True And enemy\speed > 0.00 Then Animate2(enemy\obj, AnimTime(enemy\obj), 0, 14, 10*enemy\speed)
				If DO_ANIMATION=True And enemy\speed = 0.00 Then Animate2(enemy\obj, AnimTime(enemy\obj), 205, 299, 0.08)			
			Else
				If DO_ANIMATION=True Then Animate2(enemy\obj, AnimTime(enemy\obj), 32, 44, 0.2)
			EndIf
		;EndIf 
		
		If EntityVisible(enemy\collider, camera) And BlurTimer < 160 And EndingSceneMod = False Then
			range# = Distance2(EntityX(enemy\collider),EntityY(enemy\collider),EntityZ(enemy\collider))
			BlurTimer = min(max(5.0-range#,0.0)*80,160)
			ZoomTimer = max(ZoomTimer+0.1+1.0*40.0/max(200.0,Abs(ZoomTimer)),-400.0)
		EndIf 
		
		If (Not EntityVisible(enemy\collider, camera)) And enemy\playerlastseen Then
			enemy\playerlastx# = EntityX(collider)
			enemy\playerlastz# = EntityZ(collider)
			enemy\playerlastseen = False
		ElseIf EntityVisible(enemy\collider, camera) Then
			enemy\playerlastseen = True
		EndIf
		
		MoveEntity(enemy\collider, 0,-1,0)
		MoveEntity(collider, 0,-1,0)	
		
		If EntityCollided(enemy\collider,hit_map) Then
			enemy\yspeed = 0
		Else
			enemy\yspeed = enemy\yspeed - 0.004
			TranslateEntity enemy\collider,0,enemy\yspeed,0	
		EndIf
					 
	Next
End Function 

Function CreateEnemy.ENEMIES(nx#,ny#,nz#,texture) 
	;If CurrEnemy <> Null Then
	;	FreeEntity CurrEnemy\collider
	;	FreeEntity CurrEnemy\obj
	;	Delete CurrEnemy
	;	
	;	CurrEnemy = Null
	;EndIf
	

	ny = ny + 0.2
	
	enemy.ENEMIES = New ENEMIES
	
	enemy\steptimer# = 0.0
	
	enemy\obj = LoadAnimMesh("GFX\npc\mental.b3d");CopyMesh(mentalmesh)
	ScaleEntity enemy\obj, 0.15,0.15,0.15 ;0.17
	
	enemy\collider = CreatePivot()
	PositionEntity enemy\collider, nx,ny,nz
	PositionEntity enemy\obj, nx,ny-0.05,nz	
	EntityType enemy\collider, hit_player
	EntityRadius enemy\collider, 0.2,0.5
	
	enemy\soundemitter = CreatePivot()
	ScaleEntity enemy\soundemitter, 0.6,0.6,0.6
	PositionEntity enemy\soundemitter, nx,ny,nz

	
	enemy\dorotation = True
	
	;enemy\collider2 = CreatePivot()
	;EntityRadius enemy\collider2, 2	
	
	EntityTexture enemy\obj, texture 
	
	Return enemy.ENEMIES
End Function

Function UpdateGlimpses()
	For g.glimpses = Each GLIMPSES
		If PlayerFloor-1 > Int((-EntityY(g\obj)-0.5)/2) Then
			FreeEntity g\obj
			Delete g
		EndIf
		
		If g <> Null Then
			If PlayerFloor+1 >= Int((-EntityY(g\obj)-0.5)/2) Then 
				If Distance2(EntityX(g\obj),EntityY(collider),EntityZ(g\obj))<2.4 Or (Distance2(EntityX(g\obj),EntityY(collider),EntityZ(g\obj))<2.65 And Rand(0,15) = 1) And EntityVisible(g\obj, camera) Then
					If EntityVisible(g\obj, camera) And EntityInView(g\obj, camera) And Rand(0,2)=1 Then EmitSound(NoSFX, g\obj)
					
					FreeEntity g\obj
					Delete g
				EndIf
			EndIf
		EndIf
	Next
End Function

Function Animate2(ent, curr#, start, quit, speed#)
	SetAnimTime ent, curr + speed
	If AnimTime(ent) > quit Then SetAnimTime ent, start
	If AnimTime(ent) < start Then SetAnimTime ent, quit
End Function 

Function RestartGame()
	For room.FLOORS = Each FLOORS
		FreeEntity room\mesh
		FreeEntity room\sign
		Delete room
	Next
	For enemy.ENEMIES = Each ENEMIES 
		FreeEntity enemy\obj
		FreeEntity enemy\collider
		Delete enemy
	Next
	For glimpse.GLIMPSES = Each GLIMPSES 
		FreeEntity glimpse\obj
		Delete glimpse
	Next
	
	For obj.OBJECTS = Each OBJECTS 
		FreeEntity obj\mesh
		Delete obj
	Next

	For i = 0 To flooramount-1
		FloorTimer(i) = 0
		FloorActions(i) = 0
	Next
	CameraFogRange(camera, 1, 6.3)
	GameStarted = False

	EntityType collider, 0
	PositionEntity collider,-2.5,-1.3,-0.5
	EntityRadius (collider, ColliderXRadius,ColliderYRadius)
	EntityType collider, hit_player
	
	IsPaused = False
	PauseTimer = 0
	PauseBool = False
	GAME_END = False
	dropspeed# = 0.000
	steptimer = 0
	breathtimer = 0
	crouchtimer = 0
	IsCrouched = False
	killtimer = 0
	MusicTimer = 100
	blurtimer = 350
	introtimer = 150
	DeepMusicON = False
	
	AmbientLight Brightness+34,Brightness+34,Brightness+34
	
	ChannelVolume MusicChannel,0.00
	CreateMap(flooramount)
	CreateGlimpses()
	
	If area = "The Second" Then
		PositionEntity collider,0.5,-280.5,-0.5
		MUSIC_ON = True
		MusicTimer = 0
		GameStarted = True
		AmbientLight BRIGHTNESS,BRIGHTNESS,BRIGHTNESS
		DeepMusicON = True
	Else
		If sector = "Lower" Then
			PositionEntity collider,7.7,-98.5,-13.0
			GameStarted = True
			DeepMusicON = True
		EndIf
	EndIf
	
	PlayerFloor = (-EntityY(collider)-0.3)/2+0.1
	
	MoveMouse viewport_center_x, viewport_center_y
	MoveEntity collider, 0.0, 0.1, 0.0
	RotateEntity collider, 0.0, -90.0, 0.0
	
	StopChannel MusicChannel
	StopChannel SoundChannel
	StopChannel ChaseChannel
	
End Function

Function Kill()
	If KillTimer = 1 Then PlaySound DeathSFX
	
	KillTimer=KillTimer+1
	
	AmbientLight 255-KillTimer, 100-KillTimer, 100-KillTimer
	If KillTimer < 90 Then 
		PositionEntity camera, EntityX(collider), EntityY(collider)+0.85-(KillTimer/100.0), EntityZ(collider) 
		MoveEntity camera, side, up, 0
		RotateEntity camera, -KillTimer, EntityYaw(camera), EntityRoll(collider)-(KillTimer/2)
		ChannelVolume MusicChannel,1.00-((KillTimer+1.0)/90.0)
		ChannelVolume SoundChannel,1.00-((KillTimer+1.0)/90.0)
		ChannelVolume SoundChannel2,1.00-((KillTimer+1.0)/90.0)
	EndIf
	
	If KillTimer>90 Then 
		AmbientLight 150-KillTimer, 0, 0
		If KillTimer > 150 Then
		
			AmbientLight 0, 0, 0
			
			Local FloorZ#,FloorY#,StartX#,EndX#
			
			If PlayState=GAME_SERVER Then
				PlayerFloor=max(PlayerFloor/2,1)
				FloorY#=-(PlayerFloor-1)*2-1.0
				If Floor(PlayerFloor/2.0)=Ceil(PlayerFloor/2.0) Then ;parillinen
					FloorZ#=-6.54
					StartX# = 7.2 
					EndX# = 0.8
				Else ;pariton
					FloorZ#=-0.31
					StartX# = 0.8
					EndX# = 7.2
				EndIf
				
				PositionEntity collider,Rnd(StartX,EndX),FloorY+1.7,FloorZ,True
				;ResetEntity collider
				If LinePick(EntityX(collider,True),EntityY(collider,True),EntityZ(collider,True),0.0,-40.0,0.0,0.0)<>0 Then
					PositionEntity collider,EntityX(collider,True),PickedY()+0.5,EntityZ(collider,True),True
					;ResetEntity collider
					DebugLog "PICKED!"
				EndIf
				
				KillTimer = 0
				AmbientLight Brightness,Brightness,Brightness
				UpdateWorld
				
				Return
			EndIf
			
			If KillTimer > 240 And PlayState = GAME_SOLO Then
				temp = False
				PauseTimer = 0
				While temp = False
					Color 10,10,10
					Cls
					RenderWorld
					UpdateBlur(1.00)
					
					SetFont font
					Color 10,10,10
					Text (GraphicsWidth () / 2)-227,(GraphicsHeight () / 2)-115,"YOU DIED"
					Color PauseTimer,PauseTimer,PauseTimer
					Text (GraphicsWidth () / 2)-224,(GraphicsHeight () / 2)-118,"YOU DIED"
					
					SetFont font1
					Color 10,10,10
					Text (GraphicsWidth () / 2)-114,(GraphicsHeight () / 2)+2,"Press ESC to restart"
					Color PauseTimer,PauseTimer,PauseTimer
					Text (GraphicsWidth () / 2)-111,(GraphicsHeight () / 2),"Press ESC to restart"
					
					Color 10,10,10
					Text (GraphicsWidth () / 2)-114,(GraphicsHeight () / 2)+21,"Press SPACEBAR to quit"
					Color PauseTimer,PauseTimer,PauseTimer
					Text (GraphicsWidth () / 2)-111,(GraphicsHeight () / 2)+19,"Press SPACEBAR to quit"
					
					Flip
					Delay 20
					
					If PauseTimer > 200 Then
						PauseBool = True
					ElseIf PauseTimer < 100 Then
						PauseBool = False
					EndIf
					
					If PauseBool Then
						PauseTimer = PauseTimer - 1
					Else
						PauseTimer = PauseTimer + 1
					EndIf
					
					If KeyHit(1) Then
						IsPaused = False
						temp = True
						PauseTimer = 0
						MoveMouse viewport_center_x, viewport_center_y
					EndIf
					If KeyDown(57) Then
						End
					EndIf
				Wend
				RestartGame()
			EndIf
		EndIf
	EndIf
End Function 
