Const ACT_STEPS = 1, ACT_LIGHTS = 2, ACT_FLASH = 3, ACT_WALK = 4, ACT_KALLE = 6, ACT_BREATH = 7
Const ACT_PROCEED = 8, ACT_TRAP=9, ACT_173 = 11, ACT_CELL = 12, ACT_LOCK = 13
Const ACT_RADIO2 = 15, ACT_RADIO3 = 16, ACT_RADIO4 = 17, ACT_TRICK1 = 18, ACT_TRICK2 = 19
Const ACT_ROAR = 20, ACT_DARKNESS = 21, ACT_WAIT = 22, ACT_BEHIND = 23, ACT_CHARGE173 = 24, ACT_ENDING = 25, ACT_LIGHT = 26, ACT_ELEVATOR = 27
Const ACT_BLUR = 28, ACT_BROKENROOM = 29, ACT_173_2 = 30, ACT_BIGSTAIRSROOM = 31, ACT_MAZE = 32, ACT_NOTHING = 33, ACT_RUN = 34, ACT_RUN_2 = 35
Const ACT_RUN_3 = 36, ACT_RUN_4 = 37, ACT_ILLUSIONS = 38, ACT_ILLUSIONS_2 = 39, ACT_HALLWAYTRAP = 40, ACT_TRICK3 = 41, ACT_ENDING_2 = 42, ACT_TRANSITION = 43, ACT_ATTENTION = 44
Const ACT_ELEVATOR_START = 45, ACT_ELEVATOR_END = 46, ACT_FLASH_2 = 47, ACT_CELL_2 = 48, ACT_CORNER_TRAP = 49, ACT_MENTAL_TRAP = 50, ACT_TURNAROUND = 51, ACT_UNKNOWN = 52, ACT_SPIDER = 53, ACT_SUDDEN_ATTACK = 54
Const ACT_GORIGHT = 55, ACT_RANDOM_SOUND = 56

Function CreateFloor.FLOORS(mesh, floornum)
	room.FLOORS = New FLOORS
	room\mesh = CopyMesh(mesh)
	
	EntityPickMode room\mesh, 2
	EntityType room\mesh, hit_map
	
	If Floor(floornum/2.0)=Ceil(floornum/2.0) Then 
		PositionEntity(room\mesh, 0,-floornum*2,0)		
	Else 
		TurnEntity room\mesh, 0, 180, 0
		PositionEntity(room\mesh,8,-floornum*2,-7)
	EndIf
	
	If floornum = 0 Or floornum = 140 Then Return
	
	number$=""
		
		If floornum > 40 Then
			Select Rand(700)
				Case 1
					number = "!"
				Case 2
					number = Rand(1200,2400)
				Case 3
					number = "662"
				Case 4
					number = "LEFT"
				Case 5
					number = "D AT "
				Case 6
					number = "stop"
				Case 7
					number = "CA T ON"
				Case 8
					number = "pro l m"
				Case 9
					number = "b hin  y  "
				Case 10
					number = " "
				Case 11
					number = "ifrfk"
				Default
					number = (floornum+1)
			End Select
		Else
			number = (floornum+1)
		EndIf
		
		If (floornum > 70 And Rand(6) = 1) Or (floornum > 100 And Rand(3) = 1) Then
			number = ""
			For n = 1 To Rand(4)
				number = number + Chr(Rand(33,122))
			Next
		EndIf
		
		FloorNumberTexture(floornum)=CreateTexture(512,512) 	
		
		room\sign = CreateCube()
		ScaleEntity room\sign, 0.25,0.25,0.25
		
		Cls
		DrawImage sign, 0,0
		Color 0,0,0
		
		Text(256,256,number,True,True)
		
		CopyRect(0,0,512,512,0,0,BackBuffer(),TextureBuffer(FloorNumberTexture(floornum)) )
		
		EntityTexture room\sign,FloorNumberTexture(floornum)
		
		If Floor(floornum/2.0)=Ceil(floornum/2.0) Then 
			PositionEntity(room\sign, -0.24,-floornum*2-0.6,-0.5)
		Else
			PositionEntity(room\sign,7.4+0.6+0.24,-floornum*2-0.6,-7+0.5)
		EndIf

End Function

Function CreateGlimpses()
	Local FloorX#, FloorY#, FloorZ#
	
	If area = "The Second" Then Return
	
	For i = 8 To 100
		If (FloorActions(i) = 0) Then;And Rand(0,2)=0 Then 
			FloorX# =4
			FloorY#=-(i-1)*2-1.0
			
			If Floor(i/2.0)=Ceil(i/2.0) Then ;parillinen
				FloorZ=-6.75
				StartX = 7.5 
				EndX = 0.5
			Else ;pariton
				FloorZ=-0.25
				StartX = 0.5 
				EndX = 7.5
			EndIf
			
			CreateGlimpse(Floor(Rand(StartX,EndX))+0.5, FloorY,Floor(Rand(FloorZ,FloorZ+5.0))+0.5, GlimpseTextures(Rand(0,3)))
		EndIf 
	Next
	
	
End Function

Function CreateMap(floors)
	;The First Area rooms
	map0 = LoadMesh("GFX\map0.x")   ; First room. The player must proceed to the 6xt floor to begin
	map = LoadMesh("GFX\map.x")     ; Default staircase hallway. You will cross through many of these; 087-B-1 may appear at those
	map1 = LoadMesh("GFX\map1.x")   ; Room with an window where 087-B-2 may appear
	map2 = LoadMesh("GFX\map2.x")   ; Room where 087-B-2 may appear
	map3 = LoadMesh("GFX\map3.x")   ; Big room with an stair leading to the lower floor
	map4 = LoadMesh("GFX\map4.x")
	map5 = LoadMesh("GFX\map5.x")	
	map6 = LoadMesh("GFX\map6.x")	; Room with 3 hallways leading to the same place
	map7 = LoadMesh("GFX\map7.x")	; Small room with column
	map8 = LoadMesh("GFX\map8.x")	; Big room with pit in center
	map9 = LoadMesh("GFX\map9.x")	; Hallway with many turns
	map10 = LoadMesh("GFX\map10.x")	; Hallway with many turns
	map11 = LoadMesh("GFX\map11.x")	; ACT_WAIT
	map12 = LoadMesh("GFX\map12.x")	; Big room with many pits
	map13 = LoadMesh("GFX\map13.x")	; Long hallway, also ACT_BEHIND
	map14 = LoadMesh("GFX\map14.x") ; Hallway with window
	map15 = LoadMesh("GFX\map15.x") ; Hallway with upstairs and downstairs
	map16 = LoadMesh("GFX\map16.x") ; ACT_BIGSTAIRSROOM
	map17 = LoadMesh("GFX\map17.x") ; ACT_BLUR
	map18 = LoadMesh("GFX\map18.x") ; Maze
	map19 = LoadMesh("GFX\map19.x") ; Room with window
	map20 = LoadMesh("GFX\map20.x") ; Room with broken wall
	map21 = LoadMesh("GFX\map21.x") ; Room with broken wall 2
	map22 = LoadMesh("GFX\map22.x") ; ACT_173_2
	map23 = LoadMesh("GFX\map23.x") ; Unknown Event
	map24 = LoadMesh("GFX\ending.x")
	map26 = LoadMesh("GFX\map26.x") ; ACT_RUN_2, ACT_RUN_3
	map27 = LoadMesh("GFX\map27.x") ; Hallway with window
	map28 = LoadMesh("GFX\map28.x") ; Cross
	map_maze = LoadMesh("GFX\act_maze.x") ; ACT_MAZE
	elevator = LoadMesh("GFX\elevator.x") ; ACT_WAIT
	mapending = LoadMesh("GFX\mapending.x")
	mapnothing = LoadMesh("GFX\mapnothing.x")
	map_transition = LoadMesh("GFX\map_a1_transition.x")
	map_elevator = LoadMesh("GFX\map_elevator.x")
	map_elevator_end = LoadMesh("GFX\map_elevator_end.x")
	map_endingScene = LoadMesh("GFX\endingScene.b3d")
	
	;The Second Area rooms
	map0_a2 = LoadMesh("GFX\map0_a2.x")	;First room
	map_a2 = LoadMesh("GFX\map_a2.x")	;Hallway
	map1_a2 = LoadMesh("GFX\map1_a2.x") ;Box room
	map2_a2 = LoadMesh("GFX\map2_a2.x") ;ACT_TRICK3
	map3_a2 = LoadMesh("GFX\map3_a2.x") ;Maze 1, ACT_ILLUSIONS
	map4_a2 = LoadMesh("GFX\map4_a2.x") ;Maze 2, ACT_ILLUSIONS_2
	map5_a2 = LoadMesh("GFX\map5_a2.x") ;Hallway with a tube
	map6_a2 = LoadMesh("GFX\map6_a2.x") ;Choice hallway
	mapending_a2 = LoadMesh("GFX\mapending_a2.x")
	
	FloorTestMode = False
	
	;Create door
	door = CreateCube()
	ScaleEntity(door, 0.5,1,0.5)
	EntityType door, hit_map
	PositionEntity(door, -3.5, -1, -0.5)
	
	doortexture = LoadTexture("GFX\map\door.jpg")
	EntityTexture(door, doortexture)
	
	label = CreateCube()
	ScaleEntity(label, 0.35,0.35,0.35)
	EntityType label, hit_map
	PositionEntity(label, 0.34, -0.7, -1.49)
	
	labeltexture = LoadTexture("GFX\map\label.jpg")
	EntityTexture(label, labeltexture)
	
	;
	;	Upper Sector
	;
	
	FloorActions(1)=ACT_PROCEED
	FloorTimer(1)=1
	
	temp=Rand(3,4)
	FloorActions(temp)=ACT_RADIO2
	FloorTimer(temp)=Rand(150)			
	
	temp=Rand(5,6)
	FloorActions(temp)=ACT_RADIO3
	FloorTimer(temp)=Rand(150)		
	
	FloorActions(7)=ACT_LOCK
	FloorTimer(7)=1	

	If Rand(6)=1 Then
		temp=Rand(8,9)
		FloorActions(temp)=ACT_RADIO4
		FloorTimer(temp)=Rand(150)	
	EndIf
	
	If Rand(5) = 1 Then
		temp=Rand(10,11)
		FloorActions(temp)=ACT_BREATH
		FloorTimer(temp)=1
	EndIf
	
	If Rand(5) = 1 Then
		temp=Rand(12,13)
		FloorActions(temp)=ACT_STEPS
		FloorTimer(temp)=1
	EndIf

	
	temp=Rand(15,50)
	FloorActions(temp)=ACT_LIGHT
	FloorTimer(temp)=1

	If Rand(10)<10 Then 
		temp = Rand(8,14)
		FloorActions(temp)=ACT_FLASH
		FloorTimer(temp)=Rand(1,3)
	EndIf
	
	temp = Rand(14,19)
	FloorActions(temp)=ACT_LIGHTS
	FloorTimer(temp)=1
	
	Select Rand(4)
		Case 1
			temp = Rand(20,23)
			FloorActions(temp)=ACT_TRICK1
			FloorTimer(temp)=1
		Case 2
			temp = Rand(20,23)
			FloorActions(temp)=ACT_TRICK2
			FloorTimer(temp)=1
	End Select 
	
	If Rand(5) = 1 Then
		temp = Rand(20,24)
		FloorActions(temp)=ACT_CELL
		FloorTimer(temp)=1
	EndIf
	
	If Rand(7) < 7 Then
		temp = Rand(25,30)
		FloorActions(temp)=ACT_RUN+Rand(0,3)
		FloorTimer(temp)=1
	EndIf
	
	temp = Rand(31,35)
	FloorActions(temp)=ACT_173
	FloorTimer(temp)=1
	
	temp = Rand(37,42)
	FloorActions(temp)=ACT_WAIT
	FloorTimer(temp)=1
	
	If Rand(3) = 1 Then
		temp = Rand(46,52)
		FloorActions(temp)=ACT_FLASH
		FloorTimer(temp)=1
	Else
		temp = Rand(46,52)
		FloorActions(temp)=ACT_BEHIND
		FloorTimer(temp)=1
	EndIf
	
	temp = Rand(43,47)
	FloorActions(temp)=ACT_RUN+Rand(0,3)
	FloorTimer(temp)=1
	
	;
	;	Lower Sector
	;
	
	If Rand(0,100) < 30 Then
		temp = Rand(52/2,90/2)*2
		FloorActions(temp)=ACT_SPIDER
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 30 Then
		temp = Rand(52/2,90/2)*2
		FloorActions(temp)=ACT_UNKNOWN
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 50 Then
		temp = Rand(40,90)
		FloorActions(temp)=ACT_CORNER_TRAP
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 50 Then
		temp = Rand(40,90)
		FloorActions(temp)=ACT_MENTAL_TRAP
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 40 Then
		temp = Rand(40,90)
		FloorActions(temp)=ACT_CELL_2
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 30 Then
		temp = Rand(52,90)
		FloorActions(temp)=ACT_ATTENTION
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 15 Then
		temp = Rand(52,90)
		FloorActions(temp)=ACT_TURNAROUND
		FloorTimer(temp)=1
	EndIf
	
	temp = Rand(52,90)
	FloorActions(temp)=ACT_RANDOM_SOUND
	FloorTimer(temp)=1
	temp = Rand(52,90)
	FloorActions(temp)=ACT_CHARGE173
	FloorTimer(temp)=1
	temp = Rand(52,90)
	FloorActions(temp)=ACT_RUN+Rand(0,3)
	FloorTimer(temp)=1
	temp = Rand(52,90)
	FloorActions(temp)=ACT_ROAR
	FloorTimer(temp)=1		
	temp = Rand(52,90)
	FloorActions(temp)=ACT_FLASH
	FloorTimer(temp)=1
	If Rand(0,100)<40 Then
		temp = Rand(52/2,90/2)*2
		FloorActions(temp)=ACT_BROKENROOM
		FloorTimer(temp)=1
	EndIf
	
	
	If Rand(0,100) < 50 Then
		temp = Rand(52/2,90/2)*2
		FloorActions(temp)=ACT_GORIGHT
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 70 Then
		temp = Rand(52,90)
		FloorActions(temp)=ACT_SUDDEN_ATTACK
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 90 Then
		temp = Rand(52,90)
		FloorActions(temp)=ACT_MAZE
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 80 Then
		temp = Rand(52,90)
		FloorActions(temp)=ACT_ELEVATOR
		FloorTimer(temp)=1
	EndIf
	If Rand(0,100) < 90 Then
		temp = Rand(52,90)
		FloorActions(temp)=ACT_173_2
		FloorTimer(temp)=1
	EndIf
	
	If Rand(0,100) < 80 Then
		temp = 0
		While temp = 0 Or temp Mod 2 = 1
			temp = Rand(52,80)
		Wend
		FloorActions(temp)=ACT_BLUR
		FloorTimer(temp)=1
	EndIf
	
	; Important Events
	
	FloorActions(50) = ACT_TRANSITION
	FloorTimer(50) = 1
	
	FloorActions(92) = ACT_ELEVATOR_START
	FloorTimer(92) = 1
	
	FloorActions(126) = ACT_ELEVATOR_END
	FloorTimer(126) = 1

	temp = 127
	FloorActions(temp)=ACT_ENDING
	FloorTimer(temp)=1
	FloorActions(temp+1)=ACT_NOTHING
	FloorTimer(temp+1)=2
	FloorActions(temp+2)=ACT_NOTHING
	FloorTimer(temp+2)=2
	
	temp = 51
	While temp = 0 Or temp Mod 2 = 1 Or FloorActions(temp-2) = ACT_BLUR
		temp = Rand(52,80)
	Wend
	
	FloorActions(temp)=ACT_BIGSTAIRSROOM
	FloorTimer(temp)=1
	
	;
	;	Second Area
	;
	
	temp = even(Rand(142,146))
	FloorActions(temp)=ACT_HALLWAYTRAP
	FloorTimer(temp)=1
	
	temp = even(Rand(147,150))+1
	FloorActions(temp)=ACT_ILLUSIONS+Rand(0,1)
	FloorTimer(temp)=1
	
	temp = even(Rand(151,154))+1
	FloorActions(temp)=ACT_TRICK3
	FloorTimer(temp)=1
	
	temp = even(Rand(155,159))+1
	FloorActions(temp)=ACT_ILLUSIONS+Rand(0,1)
	FloorTimer(temp)=1
	
	temp = even(162)+1
	FloorActions(temp)=ACT_ENDING_2
	FloorTimer(temp)=1
	FloorActions(temp+1)=ACT_NOTHING
	FloorTimer(temp+1)=2
	FloorActions(temp+2)=ACT_NOTHING
	FloorTimer(temp+2)=2
	floorTimer(200) = 2
	floorTimer(199) = 2
	
	SetFont font 
	
	Firstfloor = 0
	If PlayState = GAME_SOLO Then
		If sector = "Lower" Then firstfloor = 49 : FloorTimer(50) = 0
		If area = "The Second" Then Firstfloor = 140
	EndIf
	
	If firstfloor > 0 Then
		For i = 0 To firstfloor
			FloorActions(i) = 0
			FloorTimer(i) = 0
		Next
	EndIf

	For i = Firstfloor To floors-1
		If i > 135 Then Exit
		If i = 0 Then
			CreateFloor(map0,i) : MapString = MapString+"00"
		ElseIf i < 7 And FloorTestMode = False Then
			CreateFloor(map,i) : MapString = MapString+"99"
		Else
			Select FloorActions(i+1)
				Case ACT_LIGHT
					If Rand(0,2)=0 Then
						CreateFloor(map2,i) : MapString = MapString+"02"
					ElseIf Rand(0,2)=0 Then
						CreateFloor(map4,i) : MapString = MapString+"04"
					Else
						CreateFloor(map13,i) : MapString = MapString+"13"
					EndIf
				Case ACT_GORIGHT
					CreateFloor(map4,i) : MapString = MapString+"04"
				Case ACT_SUDDEN_ATTACK
					CreateFloor(map3,i) : MapString = MapString+"03"
				Case ACT_173
					CreateFloor(map2,i) : MapString = MapString+"02"
				Case ACT_173_2
					CreateFloor(map22,i) : MapString = MapString+"22"
				Case ACT_CELL
					CreateFloor(map1,i) : MapString = MapString+"01"
				Case ACT_CELL_2
					CreateFloor(map14,i) : MapString = MapString+"14"
				Case ACT_CORNER_TRAP
					CreateFloor(map2,i) : MapString = MapString+"02"
				Case ACT_TRICK1
					CreateFloor(map5,i)	 : MapString = MapString+"05"
				Case ACT_TRICK2
					CreateFloor(map4,i) : MapString = MapString+"04"
				Case ACT_RUN, ACT_RUN_4, ACT_WALK, ACT_LIGHTS, ACT_TRAP, ACT_LOCK, ACT_CHARGE173
					CreateFloor(map,i) : MapString = MapString+"99"
				Case ACT_WAIT
					CreateFloor(map11, i) : MapString = MapString+"11"
				Case ACT_BEHIND
					CreateFloor(map13,i) : MapString = MapString+"13"
				Case ACT_ELEVATOR
					CreateFloor(elevator,i) : MapString = MapString+"80"
				Case ACT_BLUR
					CreateFloor(map17,i) : MapString = MapString+"17"
				Case ACT_BROKENROOM
					CreateFloor(map20,i) : MapString = MapString+"20"
				Case ACT_BIGSTAIRSROOM
					CreateFloor(map16,i) : MapString = MapString+"16"
				Case ACT_173_2
					CreateFloor(map22,i) : MapString = MapString+"22"
				Case ACT_MENTAL_TRAP
					CreateFloor(map28,i) : MapString = MapString+"28"
				Case ACT_MAZE
					CreateFloor(map_maze,i) : MapString = MapString+"81"
				Case ACT_ENDING
					CreateFloor(mapending,i) : MapString = MapString+"82"
				Case ACT_NOTHING
					CreateFloor(mapnothing,i) : MapString = MapString+"83"
				Case ACT_RUN_2, ACT_RUN_3
					CreateFloor(map26,i) : MapString = MapString+"26"
				Case ACT_TRANSITION
					CreateFloor(map_transition,i) : MapString = MapString+"84"
				Case ACT_ATTENTION
					CreateFloor(map12,i) : MapString = MapString+"12"
				Case ACT_UNKNOWN
					CreateFloor(map23,i) : MapString = MapString+"23"
				Case ACT_ELEVATOR_START
					CreateFloor(map_elevator,i) : MapString = MapString+"80"
				Case ACT_ELEVATOR_END
					CreateFloor(map_elevator_end,i) : MapString = MapString+"85"
				Case 0, ACT_FLASH
					Select Rand(0,30)
						Case 1,2
							CreateFloor(map,i) : MapString = MapString+"99"
						Case 3,4
							CreateFloor(map2,i) : MapString = MapString+"02"
						Case 5,6
							CreateFloor(map3,i) : MapString = MapString+"03"
						Case 7
							CreateFloor(map4,i) : MapString = MapString+"04"
						Case 8
							CreateFloor(map5,i) : MapString = MapString+"05"
						Case 9
							CreateFloor(map6,i) : MapString = MapString+"06"
						Case 10,11
							CreateFloor(map7,i) : MapString = MapString+"07"
						Case 12
							If i > 50 Then 
								CreateFloor(map8,i) : MapString = MapString+"08"
							Else 
								CreateFloor(map,i) : MapString = MapString+"99"
							EndIf
						Case 13
							CreateFloor(map,i)  : MapString = MapString+"99";was map9 previously
						Case 14
							CreateFloor(map,i)  : MapString = MapString+"99";was map10 previously
						Case 15
							CreateFloor(map,i) : MapString = MapString+"99"
						Case 16
							CreateFloor(map12,i) : MapString = MapString+"12"
						Case 17
							CreateFloor(map14,i) : MapString = MapString+"14"
						Case 18
							If i < 50 Then 
								CreateFloor(map15,i)  : MapString = MapString+"15"
							Else 
								CreateFloor(map,i) : MapString = MapString+"99"
							EndIf
						Case 19
							CreateFloor(map18,i) : MapString = MapString+"18"
						Case 20
							If i > 50 Then 
								CreateFloor(map19,i)  : MapString = MapString+"19"
							Else
								CreateFloor(map,i) : MapString = MapString+"99"
							EndIf
						Case 21
							If i > 50 Then 
								CreateFloor(map21,i)  : MapString = MapString+"21"
							Else 
								CreateFloor(map,i) : MapString = MapString+"99"
							EndIf
						Case 22
							If i > 50 Then 
								CreateFloor(map26,i)  : MapString = MapString+"26"
							Else 
								CreateFloor(map,i) : MapString = MapString+"99"
							EndIf
						Case 23
							If i > 50 Then
								CreateFloor(map27,i) : MapString = MapString+"27"
							Else
								CreateFloor(map,i) : MapString = MapString+"99"
							EndIf
						Default
							CreateFloor(map,i) : MapString = MapString+"99"
					End Select
				Default 
					CreateFloor(map,i) : MapString = MapString+"99"
			End Select 
		EndIf
	Next
	
	If PlayState = GAME_SOLO Then
		For i = 140 To floors-1
			If i > 170 Then Exit
			If i = 140 Then
				CreateFloor(map0_a2,i)
			Else
				Select FloorActions(i+1)
				
				Case ACT_ILLUSIONS
					CreateFloor(map3_a2,i)
				Case ACT_ILLUSIONS_2
					CreateFloor(map4_a2,i)
				Case ACT_HALLWAYTRAP
					CreateFloor(map_a2,i)
				Case ACT_TRICK3
					CreateFloor(map2_a2,i)
				Case ACT_ENDING_2
					CreateFloor(mapending_a2,i)
				Case ACT_NOTHING
					CreateFloor(mapnothing,i)
				Case 0
					Select Rand(0,8)
					
					Case 1
						CreateFloor(map_a2,i)
					Case 2
						CreateFloor(map1_a2,i)
					Case 3
						CreateFloor(map5_a2,i)
					Case 4
						CreateFloor(map6_a2,i)
					Default
						CreateFloor(map_a2,i)
					End Select
				End Select
			EndIf
		Next
	EndIf
	
	If PlayState <> GAME_SOLO Then
		For i = 0 To flooramount-1
			flooractions(i) = 0
			floortimer(i) = 0
		Next
	Else
		CreateFloor(map_endingScene,200)
	EndIf

	SetFont font1

	SetBuffer BackBuffer() 	
	
	FreeEntity map0
	FreeEntity map
	FreeEntity map1
	FreeEntity map2
	FreeEntity map3
	FreeEntity map4
	FreeEntity map5
	FreeEntity map6
	FreeEntity map7
	FreeEntity map8
	FreeEntity map9
	FreeEntity map10
	FreeEntity map11
	FreeEntity map12
	FreeEntity map13
	FreeEntity map14
	FreeEntity map15
	FreeEntity map16
	FreeEntity map17
	FreeEntity map18
	FreeEntity map19
	FreeEntity map20
	FreeEntity map21
	FreeEntity map22
	FreeEntity map23
	FreeEntity map24
	FreeEntity map26
	FreeEntity map27
	FreeEntity map28
	FreeEntity map_maze
	FreeEntity mapending
	FreeEntity elevator
	FreeEntity mapnothing
	FreeEntity map_transition
	FreeEntity map_elevator
	FreeEntity map_elevator_end
	FreeEntity testmap
	FreeEntity map_endingScene
	
	FreeEntity map0_a2
	FreeEntity map_a2
	FreeEntity map1_a2
	FreeEntity map2_a2
	FreeEntity map3_a2
	FreeEntity map4_a2
	FreeEntity map5_a2
	FreeEntity map6_a2
	FreeEntity mapending_a2
End Function
